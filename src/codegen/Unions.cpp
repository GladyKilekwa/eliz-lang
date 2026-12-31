// Unions: putting a value in one, taking a part out, and asking which part it holds.
// A union is { tag, payload }: the tag is the part's place in UnionType::parts, and the payload
// holds the part's bytes from its start.
#include "codegen/CodeGen.h"

namespace eliz::codegen {
    using sema::Type;
    using sema::UnionType;

    llvm::Value *CodeGen::payload_address(llvm::Value *address, const UnionType &type) {
        return builder_.CreateStructGEP(types_.lower(type), address, 1, "payload");
    }

    // Zeroed first: bytes the part doesn't use are still something, for the optimiser
    llvm::AllocaInst *CodeGen::union_in_memory(const UnionType &type, llvm::Value *value) {
        llvm::Type *lowered = types_.lower(type);
        llvm::AllocaInst *address = create_local(lowered, "union");
        builder_.CreateStore(value ? value : llvm::Constant::getNullValue(lowered), address);
        return address;
    }

    llvm::Value *CodeGen::wrap_in_union(llvm::Value *value, const Type &part, const UnionType &into) {
        llvm::AllocaInst *address = union_in_memory(into, nullptr);
        const auto tag = static_cast<std::uint64_t>(into.index_of(&part).value_or(0));
        builder_.CreateStore(builder_.getInt32(static_cast<std::uint32_t>(tag)), builder_.CreateStructGEP(address->getAllocatedType(), address, 0));
        if (part.kind != Type::Kind::Void) builder_.CreateStore(value, payload_address(address, into));
        return builder_.CreateLoad(address->getAllocatedType(), address);
    }

    // From a union to one that shares its parts, larger or smaller: the tags are renumbered and
    // the payload's bytes go across. A part only from is never there when it's narrowed.
    llvm::Value *CodeGen::convert_union(llvm::Value *value, const UnionType &from, const UnionType &to) {
        llvm::Value *old_tag = builder_.CreateExtractValue(value, 0);
        llvm::Value *tag = builder_.getInt32(0);
        for (std::size_t i = 0; i < from.parts.size(); ++i) {
            const auto there = to.index_of(from.parts[i]);
            if (!there) continue;
            llvm::Value *is_this = builder_.CreateICmpEQ(old_tag, builder_.getInt32(static_cast<std::uint32_t>(i)));
            tag = builder_.CreateSelect(is_this, builder_.getInt32(static_cast<std::uint32_t>(*there)), tag);
        }

        llvm::AllocaInst *source = union_in_memory(from, value);
        llvm::AllocaInst *target = union_in_memory(to, nullptr);
        builder_.CreateStore(tag, builder_.CreateStructGEP(target->getAllocatedType(), target, 0));
        const auto room = [&](const UnionType &type) {
            return layout_.getTypeAllocSize(llvm::cast<llvm::StructType>(types_.lower(type))->getElementType(1)).getFixedValue();
        };
        if (const std::uint64_t bytes = std::min(room(from), room(to)); bytes > 0)
            builder_.CreateMemCpy(payload_address(target, to), llvm::MaybeAlign(), payload_address(source, from), llvm::MaybeAlign(), bytes);
        return builder_.CreateLoad(target->getAllocatedType(), target);
    }

    // A narrowed union as what it's narrowed to: one part, or a smaller union
    llvm::Value *CodeGen::narrow_union(llvm::Value *value, const UnionType &from, const Type &to) {
        if (to.kind == Type::Kind::Union) return convert_union(value, from, static_cast<const UnionType &>(to));
        if (to.kind == Type::Kind::Void) return value; // try save(): nothing comes out, and nothing uses it
        llvm::AllocaInst *address = union_in_memory(from, value);
        return builder_.CreateLoad(types_.lower(to), payload_address(address, from));
    }

    // whether the tag says it holds one of these: a part, or any part of a smaller union
    llvm::Value *CodeGen::holds(llvm::Value *union_value, const UnionType &type, const Type &wanted) {
        llvm::Value *tag = builder_.CreateExtractValue(union_value, 0);
        llvm::Value *any = builder_.getFalse();
        for (const Type *part : sema::parts_of(&wanted)) {
            if (const auto index = type.index_of(part))
                any = builder_.CreateOr(any, builder_.CreateICmpEQ(tag, builder_.getInt32(static_cast<std::uint32_t>(*index))));
        }
        return any;
    }

    const Type *CodeGen::null_part(const UnionType &type) {
        for (const Type *part : type.parts)
            if (part->kind == Type::Kind::Null) return part;
        return nullptr;
    }

    // s is Circle
    llvm::Value *CodeGen::emit_is(const ast::IsExpr &is) {
        const auto &type = static_cast<const UnionType &>(*type_of(*is.value));
        return holds(emit_value(*is.value), type, *written_type(*is.type));
    }

    // x == null, x != null
    llvm::Value *CodeGen::emit_null_check(const ast::BinaryExpr &binary) {
        const ast::Expr &checked = type_of(*binary.lhs)->kind == Type::Kind::Null ? *binary.rhs : *binary.lhs;
        const auto &type = static_cast<const UnionType &>(*type_of(checked));
        llvm::Value *is_null = holds(emit_value(checked), type, *null_part(type));
        return binary.op == TokenKind::EqEq ? is_null : builder_.CreateNot(is_null);
    }

    // find(id) else -1, find(id) else { return }, parse(s) else as e { ... }: what it holds, unless
    // it's null or an error. What's caught is dropped, or handed to e, which drops it.
    llvm::Value *CodeGen::emit_else(const ast::ElseExpr &else_expr) {
        const auto &type = static_cast<const UnionType &>(*type_of(*else_expr.value));
        const Type &result_type = *type_of(else_expr);
        const Type &caught = *checker_.caught_by(else_expr, instance_);
        llvm::Value *value = emit_value(*else_expr.value);

        auto *present = llvm::BasicBlock::Create(context_, "present", current_->function);
        auto *missing = llvm::BasicBlock::Create(context_, "caught", current_->function);
        builder_.CreateCondBr(holds(value, type, caught), missing, present);

        builder_.SetInsertPoint(present);
        llvm::Value *held = narrow_union(value, type, result_type);
        llvm::BasicBlock *present_end = builder_.GetInsertBlock();

        builder_.SetInsertPoint(missing);
        current_->scopes.emplace_back();
        if (const Type *named = checker_.else_name_type(else_expr, instance_)) {
            llvm::AllocaInst *address = create_local(types_.lower(*named), else_expr.name);
            builder_.CreateStore(narrow_union(value, type, *named), address);
            declare_local(else_expr.name, address, named);
            if (checker_.needs_drop(named)) current_->scopes.back().cleanups.push_back(Cleanup{.address = address, .type = named});
        } else if (checker_.needs_drop(&type)) {
            drop(union_in_memory(type, value), type); // only the caught part is there to drop
        }

        if (else_expr.block) {
            emit_block(*else_expr.block);
            run_cleanups_down_to(current_->scopes.size() - 1);
            current_->scopes.pop_back();
            if (result_type.kind != Type::Kind::Void) {
                if (block_is_open()) builder_.CreateUnreachable(); // the checker made sure it leaves
                builder_.SetInsertPoint(present_end);
                return held;
            }
            // nothing comes out, so a block that carries on meets the value's path again
            auto *after = llvm::BasicBlock::Create(context_, "after_else", current_->function);
            if (block_is_open()) builder_.CreateBr(after);
            builder_.SetInsertPoint(present_end);
            builder_.CreateBr(after);
            builder_.SetInsertPoint(after);
            return held;
        }
        current_->scopes.pop_back();
        begin_temporaries();
        llvm::Value *fallback = emit_value_as(*else_expr.fallback, result_type);
        end_temporaries();
        llvm::BasicBlock *missing_end = builder_.GetInsertBlock();

        auto *after = llvm::BasicBlock::Create(context_, "after_else", current_->function);
        builder_.CreateBr(after);
        builder_.SetInsertPoint(present_end);
        builder_.CreateBr(after);
        builder_.SetInsertPoint(after);
        if (result_type.kind == Type::Kind::Void) return held;
        llvm::PHINode *result = builder_.CreatePHI(types_.lower(result_type), 2);
        result->addIncoming(held, present_end);
        result->addIncoming(fallback, missing_end);
        return result;
    }

    // try parse(s): an error goes straight back to the caller, as the function's own error
    llvm::Value *CodeGen::emit_try(const ast::TryExpr &attempt) {
        const auto &type = static_cast<const UnionType &>(*type_of(*attempt.value));
        const auto &result = static_cast<const UnionType &>(*current_->result);
        llvm::Value *value = emit_value(*attempt.value);

        auto *failed = llvm::BasicBlock::Create(context_, "failed", current_->function);
        auto *succeeded = llvm::BasicBlock::Create(context_, "succeeded", current_->function);
        llvm::Value *is_error = builder_.getFalse();
        for (const Type *error : type.errors) is_error = builder_.CreateOr(is_error, holds(value, type, *error));
        builder_.CreateCondBr(is_error, failed, succeeded);

        builder_.SetInsertPoint(failed);
        llvm::Value *passed_on = convert_union(value, type, result);
        run_cleanups_down_to(0);
        builder_.CreateRet(passed_on);

        builder_.SetInsertPoint(succeeded);
        return narrow_union(value, type, *type_of(attempt));
    }

    void CodeGen::emit_fail(const ast::FailStmt &stmt) {
        begin_temporaries();
        llvm::Value *error = emit_value_as(*stmt.error, *current_->result);
        end_temporaries();
        run_cleanups_down_to(0);
        if (block_is_open()) builder_.CreateRet(error);
    }

    // what a function that gives nothing but can fail returns when it doesn't
    llvm::Value *CodeGen::succeeded(const UnionType &type) {
        for (const Type *part : type.parts)
            if (part->kind == Type::Kind::Void) return wrap_in_union(nullptr, *part, type);
        return llvm::Constant::getNullValue(types_.lower(type));
    }

    std::optional<CodeGen::NarrowedPlace> CodeGen::narrowed_place(const ast::Expr &expr) {
        if (const auto *member = ast::as<ast::MemberExpr>(&expr)) {
            const Type *narrowed = checker_.narrowed_field(*member, instance_);
            if (!narrowed) return std::nullopt;
            // the field as declared, before narrowing
            const Type &owner = *type_of(*member->object);
            const Type *declared = nullptr;
            if (owner.kind == Type::Kind::Struct) {
                for (const auto &field : static_cast<const sema::StructType &>(owner).fields)
                    if (field.name == member->member) declared = field.type;
            } else if (owner.kind == Type::Kind::Tuple)
                declared = static_cast<const sema::TupleType &>(owner).elements[*ast::tuple_position(*member)];
            if (!declared || declared->kind != Type::Kind::Union) return std::nullopt;
            return NarrowedPlace{field_address(*member), static_cast<const sema::UnionType *>(declared), narrowed};
        }
        const auto *name = ast::as<ast::NameExpr>(&expr);
        if (!name || name->path.size() != 1) return std::nullopt;
        const Type *narrowed = checker_.narrowed_type(*name, instance_);
        if (!narrowed) return std::nullopt;
        const Local *local = find_local(name->path[0]);
        if (!local || local->type->kind != Type::Kind::Union) return std::nullopt;
        return NarrowedPlace{local->address, static_cast<const sema::UnionType *>(local->type), narrowed};
    }

    // eliz.drop and eliz.copy for a union: whatever the part it holds needs
    void CodeGen::drop_union(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *address, const UnionType &type) {
        llvm::Type *lowered = types_.lower(type);
        auto *done = llvm::BasicBlock::Create(context_, "done", function);
        llvm::Value *tag = build.CreateLoad(build.getInt32Ty(), build.CreateStructGEP(lowered, address, 0));
        llvm::SwitchInst *pick = build.CreateSwitch(tag, done);
        for (std::size_t i = 0; i < type.parts.size(); ++i) {
            const Type &part = *type.parts[i];
            if (!checker_.needs_drop(&part)) continue;
            auto *block = llvm::BasicBlock::Create(context_, "drop_part", function);
            pick->addCase(build.getInt32(static_cast<std::uint32_t>(i)), block);
            build.SetInsertPoint(block);
            build.CreateCall(drop_function(part), {build.CreateStructGEP(lowered, address, 1)});
            build.CreateBr(done);
        }
        build.SetInsertPoint(done);
    }

    llvm::Value *CodeGen::copy_union(llvm::IRBuilder<> &build, llvm::Function *function, llvm::Value *address, const UnionType &type) {
        llvm::Type *lowered = types_.lower(type);
        llvm::AllocaInst *copy = build.CreateAlloca(lowered, nullptr, "copy");
        build.CreateStore(build.CreateLoad(lowered, address), copy);

        auto *done = llvm::BasicBlock::Create(context_, "done", function);
        llvm::Value *tag = build.CreateLoad(build.getInt32Ty(), build.CreateStructGEP(lowered, address, 0));
        llvm::SwitchInst *pick = build.CreateSwitch(tag, done);
        for (std::size_t i = 0; i < type.parts.size(); ++i) {
            const Type &part = *type.parts[i];
            if (!checker_.needs_drop(&part)) continue;
            auto *block = llvm::BasicBlock::Create(context_, "copy_part", function);
            pick->addCase(build.getInt32(static_cast<std::uint32_t>(i)), block);
            build.SetInsertPoint(block);
            llvm::Value *copied = build.CreateCall(copy_function(part), {build.CreateStructGEP(lowered, address, 1)});
            build.CreateStore(copied, build.CreateStructGEP(lowered, copy, 1));
            build.CreateBr(done);
        }
        build.SetInsertPoint(done);
        return build.CreateLoad(lowered, copy);
    }
} // namespace eliz::codegen

// switch, and the names of enum members
#include "codegen/CodeGen.h"
#include "lexer/Token.h"
#include <algorithm>
#include <format>

namespace eliz::codegen {
    using sema::Type;

    // Each case is tried in order, and the first that matches runs; else, or nothing, if none does
    llvm::Value *CodeGen::emit_switch(const ast::SwitchExpr &switch_expr) {
        const Type &subject_type = *type_of(*switch_expr.subject);
        const Type *result_type = switch_expr.is_statement ? nullptr : type_of(switch_expr);
        const bool gives_value = result_type && result_type->kind != Type::Kind::Void;

        // a scope of its own, so a subject that owns memory is dropped after the switch, or by a
        // return or break inside it
        current_->scopes.emplace_back();
        llvm::Value *subject = emit_value(*switch_expr.subject);
        llvm::AllocaInst *kept = nullptr; // where case Circle as c finds its c
        const bool names_parts = std::ranges::any_of(switch_expr.cases, [](const ast::SwitchCase &arm) { return !arm.name.empty(); });
        if (checker_.owns_subject(switch_expr, instance_) || names_parts) {
            kept = create_local(subject->getType(), "subject");
            builder_.CreateStore(subject, kept);
        }
        if (checker_.owns_subject(switch_expr, instance_))
            current_->scopes.back().cleanups.push_back(Cleanup{.address = kept, .type = &subject_type});

        llvm::AllocaInst *result = gives_value ? create_local(types_.lower(*result_type), "switch_value") : nullptr;
        auto *after = llvm::BasicBlock::Create(context_, "after_switch", current_->function);

        const ast::SwitchCase *else_case = nullptr;
        for (const auto &arm : switch_expr.cases) {
            if (arm.is_else()) {
                else_case = &arm;
                continue;
            }
            auto *body = llvm::BasicBlock::Create(context_, "case", current_->function);
            auto *next = llvm::BasicBlock::Create(context_, "next_case", current_->function);
            builder_.CreateCondBr(case_matches(arm, subject, subject_type), body, next);

            builder_.SetInsertPoint(body);
            current_->scopes.emplace_back();
            if (const Type *named = checker_.case_name_type(arm, instance_)) {
                // c is the subject itself, seen as what matched; the subject still owns it
                const auto &whole = static_cast<const sema::UnionType &>(subject_type);
                llvm::Value *address = nullptr;
                if (named->kind == Type::Kind::Union) {
                    address = create_local(types_.lower(*named), arm.name);
                    builder_.CreateStore(convert_union(subject, whole, static_cast<const sema::UnionType &>(*named)), address);
                } else {
                    address = payload_address(kept, whole);
                }
                declare_local(arm.name, address, named);
            }
            emit_case(arm, result, result_type);
            current_->scopes.pop_back();
            if (block_is_open()) builder_.CreateBr(after);
            builder_.SetInsertPoint(next);
        }

        if (else_case) {
            emit_case(*else_case, result, result_type);
            if (block_is_open()) builder_.CreateBr(after);
        } else if (gives_value) {
            builder_.CreateUnreachable(); // the checker made sure every enum member, or every part, has a case
        } else {
            builder_.CreateBr(after);
        }

        builder_.SetInsertPoint(after);
        llvm::Value *value = result ? builder_.CreateLoad(result->getAllocatedType(), result) : nullptr;
        run_cleanups_down_to(current_->scopes.size() - 1);
        current_->scopes.pop_back();
        return value;
    }

    llvm::Value *CodeGen::case_matches(const ast::SwitchCase &arm, llvm::Value *subject, const Type &type) {
        const bool is_signed_type = type.kind == Type::Kind::Integer && static_cast<const sema::IntegerType &>(type).is_signed;

        llvm::Value *any = builder_.getFalse();
        for (const auto &pattern : arm.patterns) {
            llvm::Value *matches = nullptr;
            if (type.kind == Type::Kind::Union) {
                matches = holds(subject, static_cast<const sema::UnionType &>(type), *type_of(*pattern.value)); // case Circle
            } else if (type.kind == Type::Kind::Str) {
                matches = builder_.CreateCall(str_equal(), {subject, emit_value(*pattern.value)});
            } else if (!pattern.range_end) {
                matches = builder_.CreateICmpEQ(subject, emit_value_as(*pattern.value, type));
            } else {
                // case 1..=5: from the start up to the end, which a ..= includes
                llvm::Value *from = emit_value_as(*pattern.value, type);
                llvm::Value *to = emit_value_as(*pattern.range_end, type);
                llvm::Value *above = is_signed_type ? builder_.CreateICmpSGE(subject, from) : builder_.CreateICmpUGE(subject, from);
                llvm::Value *below = pattern.inclusive
                                         ? (is_signed_type ? builder_.CreateICmpSLE(subject, to) : builder_.CreateICmpULE(subject, to))
                                         : (is_signed_type ? builder_.CreateICmpSLT(subject, to) : builder_.CreateICmpULT(subject, to));
                matches = builder_.CreateAnd(above, below);
            }
            any = builder_.CreateOr(any, matches);
        }
        return any;
    }

    // case X { ... } runs its block; case X = value gives the value, or just runs it on its own line
    void CodeGen::emit_case(const ast::SwitchCase &arm, llvm::AllocaInst *result, const Type *result_type) {
        if (arm.body) {
            emit_block(*arm.body);
            return;
        }
        if (!arm.value) return;
        begin_temporaries();
        if (result) builder_.CreateStore(emit_value_as(*arm.value, *result_type), result);
        else emit_value(*arm.value);
        end_temporaries();
    }

    // eliz.names.Direction: the member's name for each value, made the first time one is printed
    llvm::Function *CodeGen::enum_names(const Type &type) {
        if (const auto known = enum_names_.find(&type); known != enum_names_.end()) return known->second;

        const auto &enumeration = static_cast<const sema::EnumType &>(type);
        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *i64 = llvm::Type::getInt64Ty(context_);
        auto *str_type = llvm::StructType::get(context_, {pointer, i64});
        llvm::Type *number = types_.lower(type);
        auto *function = llvm::Function::Create(llvm::FunctionType::get(str_type, {number}, false), llvm::Function::InternalLinkage,
                                                std::format("eliz.names.{}", enumeration.decl.name), module_.get());
        enum_names_[&type] = function;

        llvm::IRBuilder<> build(context_);
        const auto text = [&](std::string_view name) -> llvm::Value * {
            llvm::Constant *bytes = build.CreateGlobalString(name, "name", 0, module_.get());
            llvm::Value *made = build.CreateInsertValue(llvm::UndefValue::get(str_type), bytes, 0);
            return build.CreateInsertValue(made, llvm::ConstantInt::get(i64, name.size()), 1);
        };

        auto *entry = llvm::BasicBlock::Create(context_, "entry", function);
        auto *unknown = llvm::BasicBlock::Create(context_, "unknown", function);
        build.SetInsertPoint(entry);
        llvm::SwitchInst *pick = build.CreateSwitch(function->getArg(0), unknown, static_cast<unsigned>(enumeration.members.size()));
        for (const auto &member : enumeration.members) {
            auto *block = llvm::BasicBlock::Create(context_, member.name, function);
            pick->addCase(llvm::cast<llvm::ConstantInt>(llvm::ConstantInt::get(number, member.value)), block);
            build.SetInsertPoint(block);
            build.CreateRet(text(member.name));
        }
        build.SetInsertPoint(unknown); // only a number that came from C could get here
        build.CreateRet(text("?"));
        return function;
    }
} // namespace eliz::codegen

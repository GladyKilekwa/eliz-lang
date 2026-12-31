// == and != on structs, tuples, arrays, slices and unions: equal when every part is
#include "codegen/CodeGen.h"
#include "lexer/Token.h"

namespace eliz::codegen {
    using sema::Type;

    namespace {
        bool compared_by_parts(const Type &type) {
            switch (type.kind) {
                case Type::Kind::Struct:
                case Type::Kind::Tuple:
                case Type::Kind::Array:
                case Type::Kind::Slice:
                case Type::Kind::Union: return true;
                default: return false;
            }
        }
    } // namespace

    // Null when the two sides are simple enough for emit_comparison
    llvm::Value *CodeGen::emit_equality(const ast::BinaryExpr &binary, const Type &lhs_type, const Type &rhs_type) {
        if (binary.op != TokenKind::EqEq && binary.op != TokenKind::BangEq) return nullptr;
        if (!compared_by_parts(lhs_type) && !compared_by_parts(rhs_type)) return nullptr;

        llvm::Value *lhs = emit_value(*binary.lhs);
        llvm::Value *rhs = emit_value(*binary.rhs);
        // p.age == 30: the 30 is put in a union like p.age's, then the two are compared
        const Type &type = lhs_type.kind == Type::Kind::Union ? lhs_type : rhs_type;
        if (&lhs_type != &type) lhs = wrap_in_union(lhs, lhs_type, static_cast<const sema::UnionType &>(type));
        if (&rhs_type != &type) rhs = wrap_in_union(rhs, rhs_type, static_cast<const sema::UnionType &>(type));

        llvm::AllocaInst *lhs_address = create_local(lhs->getType(), "compared");
        llvm::AllocaInst *rhs_address = create_local(rhs->getType(), "compared");
        builder_.CreateStore(lhs, lhs_address);
        builder_.CreateStore(rhs, rhs_address);
        llvm::Value *equal = builder_.CreateCall(equal_function(type), {lhs_address, rhs_address});
        return binary.op == TokenKind::EqEq ? equal : builder_.CreateNot(equal);
    }

    // eliz.equal.T(a, b): whether what a and b point to are equal
    llvm::Function *CodeGen::equal_function(const Type &type) {
        if (const auto known = equal_functions_.find(&type); known != equal_functions_.end()) return known->second;

        auto *pointer = llvm::PointerType::getUnqual(context_);
        auto *function = llvm::Function::Create(llvm::FunctionType::get(builder_.getInt1Ty(), {pointer, pointer}, false),
                                                llvm::Function::InternalLinkage, "eliz.equal." + sema::to_string(type), module_.get());
        equal_functions_[&type] = function;
        llvm::Value *a = function->getArg(0);
        llvm::Value *b = function->getArg(1);
        llvm::Type *lowered = types_.lower(type);

        const llvm::IRBuilderBase::InsertPointGuard keep_place(builder_);
        builder_.SetInsertPoint(llvm::BasicBlock::Create(context_, "entry", function));
        auto *different = llvm::BasicBlock::Create(context_, "different", function);
        // each part that differs goes to different; the rest go on to the next part
        const auto require = [&](llvm::Value *same) {
            auto *next = llvm::BasicBlock::Create(context_, "same", function);
            builder_.CreateCondBr(same, next, different);
            builder_.SetInsertPoint(next);
        };
        const auto parts_equal = [&](const Type &part, llvm::Value *a_part, llvm::Value *b_part) -> llvm::Value * {
            if (part.kind == Type::Kind::Null || part.kind == Type::Kind::Void) return builder_.getTrue();
            if (compared_by_parts(part)) return builder_.CreateCall(equal_function(part), {a_part, b_part});
            llvm::Type *part_lowered = types_.lower(part);
            return emit_comparison(TokenKind::EqEq, builder_.CreateLoad(part_lowered, a_part), builder_.CreateLoad(part_lowered, b_part), part);
        };
        // for i in 0..count, each element the same
        const auto elements_equal = [&](const Type &element, llvm::Value *a_start, llvm::Value *b_start, llvm::Value *count) {
            llvm::Type *element_lowered = types_.lower(element);
            llvm::BasicBlock *before = builder_.GetInsertBlock();
            auto *check = llvm::BasicBlock::Create(context_, "check", function);
            auto *body = llvm::BasicBlock::Create(context_, "element", function);
            auto *done = llvm::BasicBlock::Create(context_, "all_same", function);
            builder_.CreateBr(check);
            builder_.SetInsertPoint(check);
            llvm::PHINode *i = builder_.CreatePHI(builder_.getInt64Ty(), 2);
            i->addIncoming(builder_.getInt64(0), before);
            builder_.CreateCondBr(builder_.CreateICmpULT(i, count), body, done);
            builder_.SetInsertPoint(body);
            llvm::Value *same = parts_equal(element, builder_.CreateInBoundsGEP(element_lowered, a_start, i),
                                            builder_.CreateInBoundsGEP(element_lowered, b_start, i));
            i->addIncoming(builder_.CreateAdd(i, builder_.getInt64(1)), builder_.GetInsertBlock());
            builder_.CreateCondBr(same, check, different);
            builder_.SetInsertPoint(done);
        };

        switch (type.kind) {
            case Type::Kind::Struct: {
                const auto &fields = static_cast<const sema::StructType &>(type).fields;
                for (unsigned i = 0; i < fields.size(); ++i)
                    require(parts_equal(*fields[i].type, builder_.CreateStructGEP(lowered, a, i), builder_.CreateStructGEP(lowered, b, i)));
                break;
            }
            case Type::Kind::Tuple: {
                const auto &elements = static_cast<const sema::TupleType &>(type).elements;
                for (unsigned i = 0; i < elements.size(); ++i)
                    require(parts_equal(*elements[i], builder_.CreateStructGEP(lowered, a, i), builder_.CreateStructGEP(lowered, b, i)));
                break;
            }
            case Type::Kind::Array: {
                const auto &array = static_cast<const sema::ArrayType &>(type);
                elements_equal(*array.element, a, b, builder_.getInt64(array.length));
                break;
            }
            case Type::Kind::Slice: {
                llvm::Value *a_slice = builder_.CreateLoad(lowered, a);
                llvm::Value *b_slice = builder_.CreateLoad(lowered, b);
                llvm::Value *count = builder_.CreateExtractValue(a_slice, 1);
                require(builder_.CreateICmpEQ(count, builder_.CreateExtractValue(b_slice, 1)));
                elements_equal(*static_cast<const sema::SliceType &>(type).element, builder_.CreateExtractValue(a_slice, 0),
                               builder_.CreateExtractValue(b_slice, 0), count);
                break;
            }
            case Type::Kind::Union: {
                // the same part, holding the same thing
                const auto &the_union = static_cast<const sema::UnionType &>(type);
                llvm::Value *tag = builder_.CreateLoad(builder_.getInt32Ty(), builder_.CreateStructGEP(lowered, a, 0));
                require(builder_.CreateICmpEQ(tag, builder_.CreateLoad(builder_.getInt32Ty(), builder_.CreateStructGEP(lowered, b, 0))));
                auto *same = llvm::BasicBlock::Create(context_, "same", function);
                llvm::SwitchInst *pick = builder_.CreateSwitch(tag, same);
                for (std::size_t i = 0; i < the_union.parts.size(); ++i) {
                    const Type &part = *the_union.parts[i];
                    if (part.kind == Type::Kind::Null || part.kind == Type::Kind::Void) continue;
                    auto *block = llvm::BasicBlock::Create(context_, "part", function);
                    pick->addCase(builder_.getInt32(static_cast<std::uint32_t>(i)), block);
                    builder_.SetInsertPoint(block);
                    builder_.CreateCondBr(parts_equal(part, payload_address(a, the_union), payload_address(b, the_union)), same, different);
                }
                builder_.SetInsertPoint(same);
                break;
            }
            default:
                require(parts_equal(type, a, b));
                break;
        }
        builder_.CreateRet(builder_.getTrue());
        builder_.SetInsertPoint(different);
        builder_.CreateRet(builder_.getFalse());
        return function;
    }
} // namespace eliz::codegen

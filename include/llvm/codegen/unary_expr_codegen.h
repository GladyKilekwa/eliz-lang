#pragma once

namespace eliz
{
    llvm::Value *ast::UnaryExpr::codegen(CodegenContext cfg)
    {
        if (op.name == "BW_AND")
        {
            return rhs->codegen(CodegenContext(false));
        }
        else if (op.name == "MUL")
        {
            llvm::Value *v = rhs->codegen(CodegenContext());
            DEBUG << "[debug] " << tyToStr(v->getType()) << "\n";

            if (!v->getType()->isPointerTy())
            {
                ELLVM->errLog("The value is not a pointer (" + tyToStr(v->getType()) + "), therefore cannot be dereferenced", rhs->position);
                exit(EXIT_FAILURE);
            }

            if (!cfg.load)
                return v;

            llvm::LoadInst *res = ELLVM->builder->CreateLoad(v->getType()->getNonOpaquePointerElementType(), v, "deref");
            DEBUG << "[debug] " << tyToStr(res->getType()) << "\n";

            return res;
        }
        else if (op.name == "BANG")
        {
            llvm::Value *v = rhs->codegen(CodegenContext());
            v = castTo(v, ELLVM->builder->getInt1Ty(), rhs->position);
            v = ELLVM->builder->CreateICmpEQ(
                v, ELLVM->builder->getInt1(0), "logical.not");
            v = castTo(v, ELLVM->builder->getInt1Ty(), this->position);
            return v;
        }
        else if (op.name == "MINUS")
        {
            llvm::Value *v = rhs->codegen(CodegenContext());
            llvm::Value *zero = nullptr;
            if (v->getType()->isFloatingPointTy())
            {
                zero = llvm::ConstantFP::get(*ELLVM->ctx, llvm::APFloat(0.0));
                v = ELLVM->builder->CreateFSub(zero, v, "negate.fp");
            }
            else if (v->getType()->isIntegerTy())
            {
                zero = llvm::ConstantInt::get(ELLVM->builder->getInt32Ty(), llvm::APInt(32, 0, true));
                v = ELLVM->builder->CreateSub(zero, v, "negate.int");
            }

            return v;
        }
        else
        {
            ELLVM->errLog("Unsupported unary operator", op.pos);
            return rhs->codegen(CodegenContext());
        }
    }
} // namespace eliz

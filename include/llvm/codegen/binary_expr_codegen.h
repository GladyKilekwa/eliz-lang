#pragma once

namespace eliz
{
    llvm::Value *llvmdiv(llvm::Value *lhs, llvm::Value *rhs, NodePos position = NodePos())
    {
        rhs = castTo(rhs, ELLVM->builder->getDoubleTy(), position);
        lhs = castTo(lhs, ELLVM->builder->getDoubleTy(), position);
        if (llvm::isa<llvm::ConstantInt>(rhs))
        {
            if (llvm::dyn_cast<llvm::ConstantInt>(rhs)->isZero())
            {
                ELLVM->errLog("Attempt to divide by zero", position);
            }
        }
        else if (llvm::isa<llvm::ConstantFP>(rhs))
        {
            if (llvm::dyn_cast<llvm::ConstantFP>(rhs)->isZero())
            {
                ELLVM->errLog("Attempt to divide by zero", position);
            }
        }

        debug("[START] LLVM-DIV function ()");
        llvm::Value *zerov = llvm::ConstantFP::get(ELLVM->builder->getDoubleTy(), 0.0);
        if (!zerov)
        {
            debug("[SECTION 5] LLVM-DIV function ()");
        }

        if (!rhs || !lhs)
        {
            debug("[SECTION 6] LLVM-DIV function ()");
        }

        debug("[SECTION 3] LLVM-DIV function ()");
        llvm::Value *iszero = ELLVM->builder->CreateFCmpUEQ(
            rhs, zerov, "zerodivcheck.cond");

        debug("[SECTION 1] LLVM-DIV function ()");
        llvm::BasicBlock *ZeroBB = ELLVM->createBB("zerodivcheck.zeroexception", ELLVM->currFn);
        llvm::BasicBlock *ElseBB = ELLVM->createBB("zerodivcheck.ok", ELLVM->currFn);
        ELLVM->builder->CreateCondBr(
            iszero,
            ZeroBB,
            ElseBB);

        debug("[SECTION 2] LLVM-DIV function ()");

        ELLVM->builder->SetInsertPoint(ZeroBB);

        ELLVM->panicAbort("DivisionByZeroError: Division by zero not possible", position);

        debug("[SECTION 4] LLVM-DIV function ()");
        ELLVM->builder->CreateBr(ElseBB);
        ELLVM->builder->SetInsertPoint(ElseBB);

        debug("[END] LLVM-DIV function ()");
        return ELLVM->builder->CreateFDiv(
            lhs, rhs, "bin.div");
    }
    bool llvmisnumeric(llvm::Value *v)
    {
        if (v->getType()->isFloatingPointTy() || v->getType()->isIntegerTy())
        {
            return true;
        }

        return false;
    }
    llvm::Value *ast::BinaryExpr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        llvm::Value *left = lhs->codegen(CodegenContext());
        llvm::Value *right = rhs->codegen(CodegenContext());

        if (left->getType()->isStructTy())
        {
            llvm::Function *meth = nullptr;
            meth = structsMethods[left->getType()][getOverloadedOp(op)];
            if (meth != nullptr)
                return ELLVM->builder->CreateCall(meth, {left, right}, "call.overload.binary");
        }

        if (right->getType() != left->getType())
        {
            right = castTo(right, left->getType(), rhs->position, "Did you forget to implement the '" + getOverloadedOp(op) + "' method to the '" + tyToStr(left->getType()) + "' type?");
        }

        if (op.name == "PLUS")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFAdd(left, right, "bin.add.fp");

            return ELLVM->builder->CreateAdd(left, right, "bin.add");
        }
        else if (op.name == "MINUS")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFSub(left, right, "bin.sub.fp");

            return ELLVM->builder->CreateSub(left, right, "bin.sub");
        }

        else if (op.name == "MUL")
        {
            if (left->getType()->isFloatingPointTy())
                return ELLVM->builder->CreateFMul(left, right, "bin.mul.fp");

            return ELLVM->builder->CreateMul(left, right, "bin.mul");
        }

        else if (op.name == "DIV")
            return llvmdiv(left, right, this->position);

        else if (op.name == "MOD")
        {
            return ELLVM->builder->CreateSRem(left, right, "bin.mod");
        }

        else if (op.name == "LOW")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOLT(
                    left,
                    right,
                    "cmp.lt.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSLT(left, right, "cmp.lt");
            }
        }
        else if (op.name == "SUP")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOGT(
                    left,
                    right,
                    "cmp.gt.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSGT(left, right, "cmp.gt");
            }
        }
        else if (op.name == "NOT_EQ")
        {
            if (left->getType()->isFloatingPointTy())
                left = ELLVM->builder->CreateFCmpUNE(
                    left,
                    right,
                    "cmp.ne.fp");

            else
                left = ELLVM->builder->CreateICmpNE(
                    left,
                    right,
                    "cmp.ne");
        }
        else if (op.name == "EQ_EQ")
        {
            if (left->getType()->isFloatingPointTy())
                left = ELLVM->builder->CreateFCmpUNE(
                    left,
                    right,
                    "cmp.eq.fp");

            else
                left = ELLVM->builder->CreateICmpEQ(
                    left,
                    right,
                    "cmp.eq");
        }
        else if (op.name == "LOW_EQ")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOLE(
                    left,
                    right,
                    "cmp.le.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSLE(left, right, "cmp.le");
            }
        }
        else if (op.name == "SUP_EQ")
        {
            if (left->getType()->isFloatingPointTy())
            {
                left = ELLVM->builder->CreateFCmpOGE(
                    left,
                    right,
                    "cmp.ge.fp");
            }
            else
            {
                left = ELLVM->builder->CreateICmpSGE(left, right, "cmp.ge");
            }
        }
        else if (op.name == "AND")
        {
            // &&/and
            // left = castTo(left, ELLVM->builder->getInt1Ty());
            // right = castTo(right, ELLVM->builder->getInt1Ty());

            left = ELLVM->builder->CreateAnd(left, right, "bin.and");
        }
        else if (op.name == "OR")
        {
            // ||/or
            // left = castTo(left, ELLVM->builder->getInt1Ty());
            // right = castTo(right, ELLVM->builder->getInt1Ty());

            left = ELLVM->builder->CreateOr(left, right, "bin.or");
        }
        else if (op.name == "BW_XOR")
        {
            return ELLVM->builder->CreateXor(left, right, "bin.bw.xor");
        }
        else if (op.name == "BW_LSHIFT")
        {
            return ELLVM->builder->CreateShl(left, right, "bin.bw.shl");
        }
        else if (op.name == "BW_RSHIFT")
        {
            return ELLVM->builder->CreateAShr(left, right, "bin.bw.shr");
        }
        else
        {
            ELLVM->errLog("Unsupported binary operator: '" + op.value + "'", position);
            exit(EXIT_FAILURE);
        }

        return castTo(left, ELLVM->builder->getInt1Ty(), this->position);
    }
} // namespace eliz

#pragma once

namespace eliz
{
    llvm::Value *ast::IfStmt::codegen(CodegenContext cfg)
    {
        llvm::Value *CondV = condition->codegen(CodegenContext());
        if (!CondV)
            return nullptr;

        debug("The if statement debuug");
        CondV = castTo(CondV, ELLVM->builder->getInt1Ty(), condition->position);
        debug("After The if statement debuug");

        llvm::BasicBlock *ThenBB = ELLVM->createBB("if.then", ELLVM->currFn);
        llvm::BasicBlock *ElseBB = nullptr;

        if (elseBody != nullptr)
            ElseBB = ELLVM->createBB("if.else", ELLVM->currFn);

        llvm::BasicBlock *MergeBB = ELLVM->createBB("if.end", ELLVM->currFn);

        ELLVM->builder->CreateCondBr(
            CondV,
            ThenBB,
            (ElseBB != nullptr ? ElseBB : MergeBB));

        ELLVM->builder->SetInsertPoint(ThenBB);
        body->codegen(CodegenContext().setContinueBB(cfg.continueBB).setEndBB(cfg.endBB));
        ELLVM->builder->CreateBr(MergeBB);

        if (ElseBB != nullptr)
        {
            ELLVM->builder->SetInsertPoint(ElseBB);
            elseBody->codegen(CodegenContext().setContinueBB(cfg.continueBB).setEndBB(cfg.endBB));
            ELLVM->builder->CreateBr(MergeBB);
        }

        ELLVM->builder->SetInsertPoint(MergeBB);
        return nullptr;
    }
} // namespace eliz

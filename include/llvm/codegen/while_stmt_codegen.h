#pragma once

namespace eliz
{
    llvm::Value *ast::WhileStmt::codegen(CodegenContext cfg)
    {
        debug("The while statement debuug");
        llvm::BasicBlock *CondBB = ELLVM->createBB("while.cond", ELLVM->currFn);
        ELLVM->builder->CreateBr(CondBB);
        ELLVM->builder->SetInsertPoint(CondBB);
        llvm::Value *CondV = condition->codegen(CodegenContext());
        if (!CondV)
            return nullptr;
        CondV = castTo(CondV, ELLVM->builder->getInt1Ty(), condition->position);
        debug("After The while statement debuug");

        llvm::BasicBlock *LoopBB = ELLVM->createBB("while.loop", ELLVM->currFn);
        llvm::BasicBlock *EndBB = ELLVM->createBB("while.end", ELLVM->currFn);

        ELLVM->builder->CreateCondBr(CondV, LoopBB, EndBB);
        ELLVM->builder->SetInsertPoint(LoopBB);

        body->codegen(CodegenContext().setContinueBB(LoopBB).setEndBB(EndBB));

        ELLVM->builder->CreateBr(CondBB);
        ELLVM->builder->SetInsertPoint(EndBB);

        return nullptr;
    }
} // namespace eliz

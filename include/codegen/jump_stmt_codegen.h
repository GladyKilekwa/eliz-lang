#pragma once

namespace eliz
{
    llvm::Value *continue_stmt::codegen(CodegenContext cfg)
    {
        if (!cfg.continueBB)
        {
            ELLVM->errLog("'continue' cannot be used here", this->position);
            exit(EXIT_FAILURE);
        }
        ELLVM->builder->CreateBr(cfg.continueBB);
        return nullptr;
    }

    llvm::Value *break_stmt::codegen(CodegenContext cfg)
    {
        if (!cfg.endBB)
        {
            ELLVM->errLog("'break' cannot be used here", this->position);
            exit(EXIT_FAILURE);
        }
        ELLVM->builder->CreateBr(cfg.endBB);
        return nullptr;
    }
} // namespace eliz

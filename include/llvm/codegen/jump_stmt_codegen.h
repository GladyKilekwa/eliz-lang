#pragma once

namespace eliz
{
    llvm::Value *ast::ContinueStmt::codegen(CodegenContext cfg)
    {
        if (!cfg.continueBB)
        {
            ELLVM->errLog("'continue' cannot be used here", this->position);
            exit(EXIT_FAILURE);
        }
        ELLVM->builder->CreateBr(cfg.continueBB);
        return nullptr;
    }

    llvm::Value *ast::BreakStmt::codegen(CodegenContext cfg)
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

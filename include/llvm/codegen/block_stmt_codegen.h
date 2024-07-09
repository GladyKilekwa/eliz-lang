#pragma once

namespace eliz
{
    llvm::Value *ast::BlockStmt::codegen(CodegenContext cfg)
    {
        debug("[START] BlockStmt::codegen()");
        llvm::Value *v = nullptr;

        Scope *s = new Scope(ELLVM->currScope);
        ELLVM->currScope->addChildScope(s);
        ELLVM->currScope = s;

        for (Stmt *s : this->body)
        {
            if (!s)
                continue;

            v = s->codegen(CodegenContext().setContinueBB(cfg.continueBB).setEndBB(cfg.endBB));
        }

        s->freeVars();
        ELLVM->currScope = s->getParent();

        return v;
    }
} // namespace eliz

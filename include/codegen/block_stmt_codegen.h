#pragma once

namespace eliz
{
    llvm::Value *block_stmt::codegen(CodegenContext cfg)
    {
        debug("[START] block_stmt::codegen()");
        llvm::Value *v = nullptr;

        Scope *s = new Scope(ELLVM->currScope);
        ELLVM->currScope->addChildScope(s);
        ELLVM->currScope = s;

        for (stmt *s : this->body)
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

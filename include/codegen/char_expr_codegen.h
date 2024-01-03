#pragma once

namespace eliz
{
    llvm::Value *char_expr::codegen(CodegenConfig cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt8(this->value);
    }
} // namespace eliz

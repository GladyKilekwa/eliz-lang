#pragma once

namespace eliz
{
    llvm::Value *char_expr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt8(this->value);
    }
} // namespace eliz

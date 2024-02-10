#pragma once

namespace eliz
{
    llvm::Value *bool_literal_expr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt1(value);
    }
} // namespace eliz

#pragma once

namespace eliz
{
    llvm::Value *string_literal_expr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->CreateGlobalStringPtr(value, "const.str");
    }
} // namespace eliz

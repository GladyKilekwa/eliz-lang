#pragma once

namespace eliz
{
    llvm::Value *string_literal_expr::codegen(CodegenConfig cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->CreateGlobalStringPtr(value, "const.str");
    }
} // namespace eliz

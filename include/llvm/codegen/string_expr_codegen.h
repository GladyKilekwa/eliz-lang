#pragma once

namespace eliz
{
    llvm::Value *ast::StringLiteralExpr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->CreateGlobalStringPtr(value, "const.str");
    }
} // namespace eliz

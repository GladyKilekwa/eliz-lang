#pragma once

namespace eliz
{
    llvm::Value *ast::BoolLiteralExpr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt1(value);
    }
} // namespace eliz

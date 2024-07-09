#pragma once

namespace eliz
{
    llvm::Value *ast::CharExpr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);
        return ELLVM->builder->getInt8(this->value);
    }
} // namespace eliz

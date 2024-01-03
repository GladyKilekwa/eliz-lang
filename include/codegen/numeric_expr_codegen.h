#pragma once

namespace eliz
{
    llvm::Value *numeric_literal_expr::codegen(CodegenConfig cfg)
    {
        logInexistingMemoryAddress(cfg, this);

        if (!is_fp)
            return llvm::ConstantInt::get(ELLVM->builder->getInt32Ty(), (uint64_t)(value));
        else
            return llvm::ConstantFP::get(ELLVM->builder->getDoubleTy(), value);
    }
} // namespace eliz

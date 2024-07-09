#pragma once

namespace eliz
{
    llvm::Value *ast::NumericLiteralExpr::codegen(CodegenContext cfg)
    {
        logInexistingMemoryAddress(cfg, this);

        llvm::Value *val = nullptr;

        if (!is_fp)
            val = llvm::ConstantInt::get(ELLVM->builder->getInt32Ty(), (uint64_t)(value));
        else
            val = llvm::ConstantFP::get(ELLVM->builder->getDoubleTy(), value);

        if (cfg.ty != nullptr)
            val = castTo(val, cfg.ty, position);

        return val;
    }
} // namespace eliz

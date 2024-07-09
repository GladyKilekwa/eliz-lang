#pragma once

namespace eliz
{
    llvm::Value *ast::NullExpr::codegen(CodegenContext cfg)
    {
        if (!cfg.ty)
        {
            return ELLVM->builder->getInt32((uint32_t)0);
        }

        return llvm::Constant::getNullValue(cfg.ty);
    }
} // namespace eliz

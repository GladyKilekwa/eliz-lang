#pragma once

namespace eliz
{
    llvm::Value *ast::SizeofExpr::codegen(CodegenContext cfg)
    {
        if (!is_expr)
        {
            // Get the size of the type
            return ELLVM->builder->getInt64(
                getTySizeInBytes(
                    getTyFromEType(std::get<EType *>(this->value))));
        }

        // Get the size of the type of the expression
        return ELLVM->builder->getInt64(
            getTySizeInBytes(
                (std::get<Expr *>(this->value))->codegen(CodegenContext())->getType()));
    }
} // namespace eliz

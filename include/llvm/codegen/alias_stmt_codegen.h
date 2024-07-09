#pragma once

namespace eliz
{
    llvm::Value *ast::AliasStmt::codegen(CodegenContext cfg)
    {
        llvm::Type *ty = getTyFromEType(type);
        typeMap[identifier] = ty;
        return nullptr;
    }
} // namespace eliz

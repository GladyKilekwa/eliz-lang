#pragma once

namespace eliz
{
    llvm::Value *alias_stmt::codegen(CodegenContext cfg)
    {
        llvm::Type *ty = getTyFromEType(type);
        typeMap[identifier] = ty;
        return nullptr;
    }
} // namespace eliz

#pragma once

namespace eliz
{
    llvm::Value *defer_stmt::codegen(CodegenContext cfg)
    {
        ELLVM->currScope->addDefer(this->body);
        return nullptr;
    }
} // namespace eliz

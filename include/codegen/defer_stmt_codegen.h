#pragma once

namespace eliz
{
    llvm::Value *defer_stmt::codegen(CodegenConfig cfg)
    {
        ELLVM->currScope->addDefer(this->body);
        return nullptr;
    }
} // namespace eliz

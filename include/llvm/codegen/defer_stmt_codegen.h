#pragma once

namespace eliz
{
    llvm::Value *ast::DeferStmt::codegen(CodegenContext cfg)
    {
        ELLVM->currScope->addDefer(this->body);
        return nullptr;
    }
} // namespace eliz

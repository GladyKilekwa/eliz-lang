#pragma once

namespace eliz
{
    llvm::Value *namespace_decl::codegen(CodegenConfig cfg)
    {
        CodegenConfig config;
        config.namespaceID = this->name->symbol;

        for (auto s : this->body)
        {
            s->codegen(config);
        }

        return nullptr;
    }
} // namespace eliz

#pragma once

namespace eliz
{
    llvm::Value *program::codegen(CodegenConfig cfg)
    {
        std::vector<stmt::node_kind> UNSCOPED_NODES{
            stmt::FUNC_DEF_STMT,
            stmt::FUNC_PROTO_STMT,
            stmt::ALIAS_STMT,
            stmt::IMPORT_STMT,
            stmt::VAR_DECL_STMT,
            stmt::STRUCT_DECL_STMT,
            stmt::PROGRAM,
            stmt::NAMESPACE_DECL,
            stmt::MODULE_DECL};

        defaultReturnType =
            global_attr.hasTypeAttr("default_ret_type")
                ? getTyFromEType(global_attr.getTypeAttr("default_ret_type"))
                : ELLVM->builder->getVoidTy();

        for (stmt *s : body)
        {
            if (s == nullptr)
                continue;

            if (std::find(UNSCOPED_NODES.begin(), UNSCOPED_NODES.end(), s->tag) == UNSCOPED_NODES.end())
            {
                ELLVM->errLog("Statement has no storage function", s->position);
                exit(EXIT_FAILURE);
            }

            s->codegen(CodegenConfig());
        }
        return nullptr;
    }
} // namespace eliz

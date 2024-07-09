#pragma once

namespace eliz
{
    llvm::Value *ast::Program::codegen(CodegenContext cfg)
    {
        std::vector<Stmt::NodeKind> UNSCOPED_NODES{
            Stmt::FUNC_DEF_STMT,
            Stmt::FUNC_PROTO_STMT,
            Stmt::ALIAS_STMT,
            Stmt::IMPORT_STMT,
            Stmt::VAR_DECL_STMT,
            Stmt::STRUCT_DECL_STMT,
            Stmt::PROGRAM,
            Stmt::MODULE_DECL
        };

        defaultReturnType =
            global_attr.hasTypeAttr("default_ret_type")
                ? getTyFromEType(global_attr.getTypeAttr("default_ret_type"))
                : ELLVM->builder->getVoidTy();

        for (Stmt *s : body)
        {
            if (s == nullptr)
                continue;

            if (std::find(UNSCOPED_NODES.begin(), UNSCOPED_NODES.end(), s->tag) == UNSCOPED_NODES.end())
            {
                ELLVM->errLog("Statement has no storage function", s->position);
                exit(EXIT_FAILURE);
            }

            s->codegen(CodegenContext());
        }
        return nullptr;
    }
} // namespace eliz

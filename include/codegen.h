#pragma once
#include "ast.h"

namespace eliz
{
    std::string getOverloadedOp(token &Operator)
    {
        auto x = OVERLOADED_OP.find(Operator.name);
        if (x != OVERLOADED_OP.end())
            return OVERLOADED_OP[Operator.name];

        ELLVM->errLog("No overloaded operator possible for '" + Operator.value + "'", Operator.pos);
        exit(1);
        return "<no-op>";
    }

    void logInexistingMemoryAddress(CodegenConfig cfg, expr *exp)
    {
        if (!cfg.load)
        {
            ELLVM->errLog("Inexisting memory address for expression", exp->position);
            exit(1);
        }
    }
}

// Import the differents LLVM codegen
// methods for eliz AST Nodes
#include "codegen/alias_stmt_codegen.h"
#include "codegen/assign_expr_codegen.h"
#include "codegen/binary_expr_codegen.h"
#include "codegen/block_stmt_codegen.h"
#include "codegen/bool_expr_codegen.h"
#include "codegen/call_expr_codegen.h"
#include "codegen/char_expr_codegen.h"
#include "codegen/func_stmt_codegen.h"
#include "codegen/identifier_expr_codegen.h"
#include "codegen/if_expr_codegen.h"
#include "codegen/if_stmt_codegen.h"
#include "codegen/import_stmt_codegen.h"
#include "codegen/jump_stmt_codegen.h"
#include "codegen/member_expr_codegen.h"
#include "codegen/namespace_decl_codegen.h"
#include "codegen/null_expr_codegen.h"
#include "codegen/numeric_expr_codegen.h"
#include "codegen/program_codegen.h"
#include "codegen/return_stmt_codegen.h"
#include "codegen/sizeof_expr_codegen.h"
#include "codegen/string_expr_codegen.h"
#include "codegen/struct_decl_codegen.h"
#include "codegen/struct_literal_expr_codegen.h"
#include "codegen/subscript_expr_codegen.h"
#include "codegen/unary_expr_codegen.h"
#include "codegen/var_decl_codegen.h"
#include "codegen/while_stmt_codegen.h"
#include "codegen/defer_stmt_codegen.h"
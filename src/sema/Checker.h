#pragma once

#include "ast/Ast.h"
#include "sema/Scope.h"
#include "support/Diagnostic.h"

namespace eliz::sema {
    // Checks that a parsed file makes sense. For now: every name used must be declared, and
    // nothing is declared twice in the same scope.
    class Checker {
    public:
        explicit Checker(Diagnostics &diags) : diags_(diags) {}

        void check(const ast::File &file);

    private:
        bool declare(Scope &scope, Symbol symbol); // false, with an error, if the name is taken there
        void declare_local(Symbol symbol);          // into scope_, warning when it hides a local
        void declare_top_level(const ast::File &file);

        void check_declaration(const ast::Decl &decl);
        void check_function(const ast::FunctionDecl &function);

        void check_statement(const ast::Stmt &stmt);
        void check_block(const ast::BlockStmt &block);
        void check_expression(const ast::Expr &expr);
        void check_name(const ast::NameExpr &name);

        Diagnostics &diags_;
        Scope *scope_ = nullptr; // the innermost scope at the point being checked
    };
} // namespace eliz::sema

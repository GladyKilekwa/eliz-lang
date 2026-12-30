#pragma once

#include "ast/Ast.h"
#include "lexer/Token.h"
#include "support/Diagnostic.h"
#include <span>
#include <string_view>
#include <vector>

namespace eliz {
    class Parser {
    public:
        Parser(std::span<const Token> tokens, Diagnostics &diags);
        ast::File parse_file();

    private:
        // ---- Tokens ----
        const Token &peek(std::size_t ahead = 0) const;
        const Token &previous() const;
        const Token &advance();
        bool check(TokenKind kind) const;
        bool match(TokenKind kind);
        bool expect(TokenKind kind, std::string_view what); // reports an error when missing
        void synchronise();                                 // skips to the next declaration or statement after an error
        bool at_statement_end() const;                      // ;  }  end of file, or a newline after a token that can end a line
        void expect_statement_end();

        // ---- Declarations ----
        std::vector<ast::Attribute> parse_attributes();
        ast::Import parse_import();
        ast::Ptr<ast::Decl> parse_declaration(); // reads attributes and pub, then one of these:
        ast::Ptr<ast::FunctionDecl> parse_function();
        ast::Ptr<ast::StructDecl> parse_struct();
        ast::Ptr<ast::InterfaceDecl> parse_interface();
        ast::Ptr<ast::ExtendDecl> parse_extend();
        ast::Ptr<ast::AliasDecl> parse_alias();
        ast::Ptr<ast::VarDecl> parse_var_decl(); // global, or const at the top level
        std::vector<ast::GenericParam> parse_generic_params(); // <A, B: Shape>
        std::vector<ast::Param> parse_params(bool &is_c_variadic);

        // ---- Statements ----
        ast::Ptr<ast::Stmt> parse_statement();
        ast::Ptr<ast::BlockStmt> parse_block();
        ast::Ptr<ast::Stmt> parse_if();
        ast::Ptr<ast::Stmt> parse_while();
        ast::Ptr<ast::Stmt> parse_return();
        ast::Ptr<ast::Stmt> parse_defer();
        ast::Variable parse_variable(); // after var / const

        // ---- Expressions ----
        ast::Ptr<ast::Expr> parse_expression(int min_precedence = 0);
        ast::Ptr<ast::Expr> parse_unary();
        ast::Ptr<ast::Expr> parse_postfix(ast::Ptr<ast::Expr> expr); // calls, .member, [index]
        ast::Ptr<ast::Expr> parse_primary();
        ast::Ptr<ast::Expr> parse_typed_value(); // after @: @i64(0), @Point { ... }
        ast::Ptr<ast::Expr> parse_if_expr();     // if in expression position
        ast::Ptr<ast::Expr> parse_paren();       // (a + b) or a tuple (a, b)
        ast::Ptr<ast::Expr> parse_init_list(ast::Ptr<ast::TypeExpr> type); // { ... }, type may be null
        std::vector<ast::Ptr<ast::Expr>> parse_arguments();

        // ---- Types ----
        ast::Ptr<ast::TypeExpr> parse_type(); // after @, !<, extend, or inside another type

        std::span<const Token> tokens_; // always ends with EndOfFile
        Diagnostics &diags_;
        std::size_t pos_ = 0;
    };
} // namespace eliz

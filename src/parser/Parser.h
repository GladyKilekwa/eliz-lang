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
        ast::Ptr<ast::Expr> parse_lone_expression(); // the x in f"{x}": one expression and nothing after it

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
        ast::Ptr<ast::Decl> parse_declaration(std::vector<ast::Attribute> attributes); // reads pub, then one of these:
        ast::Ptr<ast::FunctionDecl> parse_function();
        ast::Ptr<ast::StructDecl> parse_struct();
        ast::Ptr<ast::EnumDecl> parse_enum();
        ast::Ptr<ast::InterfaceDecl> parse_interface();
        ast::Ptr<ast::ExtendDecl> parse_extend();
        ast::Ptr<ast::AliasDecl> parse_alias();
        ast::Ptr<ast::VarDecl> parse_var_decl(); // global, or const at the top level
        std::vector<ast::GenericParam> parse_generic_params(); // <A, B: Shape>
        // types_optional: a lambda's parameter types may come from the context, funct(a, b) = a < b
        std::vector<ast::Param> parse_params(bool &is_c_variadic, bool types_optional = false);
        ast::Ptr<ast::Stmt> parse_expression_body(); // = expr, as a block that returns it
        bool parse_member_functions(std::vector<ast::Ptr<ast::FunctionDecl>> &functions, std::string_view where); // { funct ... }

        // ---- Statements ----
        ast::Ptr<ast::Stmt> parse_statement();
        ast::Ptr<ast::BlockStmt> parse_block();
        ast::Ptr<ast::Stmt> parse_if();
        ast::Ptr<ast::Stmt> parse_while();
        ast::Ptr<ast::Stmt> parse_for();
        ast::Ptr<ast::SwitchExpr> parse_switch();
        ast::Ptr<ast::Stmt> parse_unpack(const Token &keyword);
        std::optional<ast::LoopName> parse_loop_name(std::vector<ast::LoopName> *parts = nullptr);
        ast::Ptr<ast::Stmt> parse_return();
        ast::Ptr<ast::Stmt> parse_defer();
        ast::Variable parse_variable(); // after var / const

        // ---- Expressions ----
        ast::Ptr<ast::Expr> parse_expression(int min_precedence = 0);
        ast::Ptr<ast::Expr> parse_unary();
        ast::Ptr<ast::Expr> parse_postfix(ast::Ptr<ast::Expr> expr); // calls, .member, [index]
        ast::Ptr<ast::Expr> parse_primary();
        ast::Ptr<ast::Expr> parse_lambda(); // funct(a @i32) @i32 = a * 2
        ast::Ptr<ast::Expr> parse_format_string(const Token &token);
        void parse_format_value(ast::FormatExpr &format, std::string_view inside, SourceLocation at);
        void set_span(ast::Expr &expr, const SourceLocation &start); // from start to the token just read
        ast::Ptr<ast::Expr> parse_name();        // x, io::println, max!<i64>
        // Each of these is called after its first token (@, if, (, {) has been consumed.
        ast::Ptr<ast::Expr> parse_typed_value(); // @i64(0), @Point { ... }
        ast::Ptr<ast::Expr> parse_if_expr();     // if c { a } else { b }
        ast::Ptr<ast::Expr> parse_paren();       // (a + b), or a tuple (a, b)
        ast::Ptr<ast::Expr> parse_init_list(ast::Ptr<ast::TypeExpr> type); // {1, 2}, {x: 1}; type may be null
        bool parse_arguments(std::vector<ast::Ptr<ast::Expr>> &args);   // up to and including the )

        // ---- Types ----
        ast::Ptr<ast::TypeExpr> parse_type();
        ast::Ptr<ast::TypeExpr> parse_union_type(); // A | B, without fails after it
        ast::Ptr<ast::TypeExpr> parse_fails(ast::Ptr<ast::TypeExpr> value, SourceLocation at);
        ast::Ptr<ast::TypeExpr> parse_single_type(); // one type, without | after it // after @, !<, extend, or inside another type
        bool expect_closing_angle();          // > or half of >>

        std::span<const Token> tokens_; // always ends with EndOfFile
        Diagnostics &diags_;
        std::size_t pos_ = 0;
        bool half_of_gtgt_used_ = false;
    };
} // namespace eliz

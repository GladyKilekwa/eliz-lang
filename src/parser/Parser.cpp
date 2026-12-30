#include "parser/Parser.h"
#include <algorithm>

namespace eliz {
    Parser::Parser(std::span<const Token> tokens, Diagnostics &diags) : tokens_(tokens), diags_(diags) {}

    ast::File Parser::parse_file() {
        ast::File file;
        return file;
    }

    // ---- Tokens ----------------------------------------------------------------------

    const Token &Parser::peek(std::size_t ahead) const {
        return tokens_[std::min(pos_ + ahead, tokens_.size() - 1)];
    }

    const Token &Parser::previous() const {
        return tokens_[pos_ == 0 ? 0 : pos_ - 1];
    }

    const Token &Parser::advance() {
        const Token &token = peek();
        if (token.kind != TokenKind::EndOfFile) pos_++;
        return token;
    }

    bool Parser::check(TokenKind kind) const {
        return peek().kind == kind;
    }

    bool Parser::match(TokenKind kind) {
        if (!check(kind)) return false;
        advance();
        return true;
    }

    bool Parser::expect(TokenKind kind, std::string_view what) {
        return false;
    }

    void Parser::synchronise() {}

    bool Parser::at_statement_end() const {
        return false;
    }

    void Parser::expect_statement_end() {}

    // ---- Declarations ----------------------------------------------------------------

    std::vector<ast::Attribute> Parser::parse_attributes() {
        return {};
    }

    ast::Import Parser::parse_import() {
        return {};
    }

    ast::Ptr<ast::Decl> Parser::parse_declaration() {
        return nullptr;
    }

    ast::Ptr<ast::FunctionDecl> Parser::parse_function() {
        return nullptr;
    }

    ast::Ptr<ast::StructDecl> Parser::parse_struct() {
        return nullptr;
    }

    ast::Ptr<ast::InterfaceDecl> Parser::parse_interface() {
        return nullptr;
    }

    ast::Ptr<ast::ExtendDecl> Parser::parse_extend() {
        return nullptr;
    }

    ast::Ptr<ast::AliasDecl> Parser::parse_alias() {
        return nullptr;
    }

    ast::Ptr<ast::VarDecl> Parser::parse_var_decl() {
        return nullptr;
    }

    std::vector<ast::GenericParam> Parser::parse_generic_params() {
        return {};
    }

    std::vector<ast::Param> Parser::parse_params(bool &is_c_variadic) {
        return {};
    }

    // ---- Statements ------------------------------------------------------------------

    ast::Ptr<ast::Stmt> Parser::parse_statement() {
        return nullptr;
    }

    ast::Ptr<ast::BlockStmt> Parser::parse_block() {
        return nullptr;
    }

    ast::Ptr<ast::Stmt> Parser::parse_if() {
        return nullptr;
    }

    ast::Ptr<ast::Stmt> Parser::parse_while() {
        return nullptr;
    }

    ast::Ptr<ast::Stmt> Parser::parse_return() {
        return nullptr;
    }

    ast::Ptr<ast::Stmt> Parser::parse_defer() {
        return nullptr;
    }

    ast::Variable Parser::parse_variable() {
        return {};
    }

    // ---- Expressions -----------------------------------------------------------------

    ast::Ptr<ast::Expr> Parser::parse_expression(int min_precedence) {
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_unary() {
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_postfix(ast::Ptr<ast::Expr> expr) {
        return expr;
    }

    ast::Ptr<ast::Expr> Parser::parse_primary() {
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_typed_value() {
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_if_expr() {
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_paren() {
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_init_list(ast::Ptr<ast::TypeExpr> type) {
        return nullptr;
    }

    std::vector<ast::Ptr<ast::Expr>> Parser::parse_arguments() {
        return {};
    }

    // ---- Types -----------------------------------------------------------------------

    ast::Ptr<ast::TypeExpr> Parser::parse_type() {
        return nullptr;
    }
} // namespace eliz

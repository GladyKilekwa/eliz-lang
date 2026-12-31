#include "parser/Parser.h"
#include "lexer/Lexer.h"
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

namespace eliz {
    namespace {
        constexpr int comparison_precedence = 2;

        // Higher binds tighter. -1: not a binary operator, so the expression ends there.
        int binary_precedence(TokenKind kind) {
            switch (kind) {
                case TokenKind::Star:
                case TokenKind::Slash:
                case TokenKind::Percent: return 7;
                case TokenKind::Plus:
                case TokenKind::Minus: return 6;
                case TokenKind::LtLt:
                case TokenKind::GtGt: return 5;
                case TokenKind::Amp: return 4;
                case TokenKind::Caret:
                case TokenKind::Pipe: return 3;
                case TokenKind::EqEq:
                case TokenKind::BangEq:
                case TokenKind::Lt:
                case TokenKind::LtEq:
                case TokenKind::Gt:
                case TokenKind::GtEq:
                case TokenKind::Is: return comparison_precedence;
                case TokenKind::AmpAmp: return 1;
                case TokenKind::PipePipe: return 0;
                default: return -1;
            }
        }

        bool starts_statement(TokenKind kind) {
            switch (kind) {
                case TokenKind::Var:
                case TokenKind::Const:
                case TokenKind::Global:
                case TokenKind::If:
                case TokenKind::While:
                case TokenKind::For:
                case TokenKind::Switch:
                case TokenKind::Return:
                case TokenKind::Fail:
                case TokenKind::Break:
                case TokenKind::Continue:
                case TokenKind::Defer: return true;
                default: return false;
            }
        }

        bool starts_declaration(TokenKind kind) {
            switch (kind) {
                case TokenKind::Funct:
                case TokenKind::Struct:
                case TokenKind::Enum:
                case TokenKind::Interface:
                case TokenKind::Extend:
                case TokenKind::Alias:
                case TokenKind::Global:
                case TokenKind::Const:
                case TokenKind::Pub:
                case TokenKind::Hash:
                case TokenKind::Import: return true; // misplaced, but should still get its own error
                default: return false;
            }
        }

        bool is_comparison(const ast::Expr &expr) {
            const auto *binary = ast::as<ast::BinaryExpr>(&expr);
            return binary && binary_precedence(binary->op) == comparison_precedence;
        }
    } // namespace

    Parser::Parser(std::span<const Token> tokens, Diagnostics &diags) : tokens_(tokens), diags_(diags) {}

    ast::File Parser::parse_file() {
        ast::File file;

        auto attributes = parse_attributes();

        if (match(TokenKind::Module)) {
            file.attributes = std::move(attributes);
            attributes.clear();

            const Token &name = peek();
            if (expect(TokenKind::Identifier, "a module name")) {
                file.module_name = name.text;
                file.module_location = name.location;
            }
            expect_statement_end();
        }

        while (check(TokenKind::Import)) {
            file.imports.push_back(parse_import());
        }

        while (!check(TokenKind::EndOfFile)) {
            const std::size_t start = pos_;

            if (attributes.empty()) attributes = parse_attributes();
            if (auto decl = parse_declaration(std::move(attributes))) {
                file.decls.push_back(std::move(decl));
            } else {
                synchronise();
                match(TokenKind::RBrace); // the end of the declaration that went wrong
            }
            attributes.clear();

            if (pos_ == start) advance(); // never get stuck on a token nothing can parse
        }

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
        if (match(kind))
            return true;
        else {
            if (!check(TokenKind::Error)) // the lexer already reported it
                diags_.error("unexpected-token", std::format("Expected {} but found '{}' instead", what, peek().text), peek().location);
            return false;
        }
    }

    // After a broken declaration: skip to the next line that starts a declaration, or to
    // the } that closes the body we're in (an extend or interface). Braces opened while
    // skipping are skipped whole.
    void Parser::synchronise() {
        int depth = 0;

        while (!check(TokenKind::EndOfFile)) {
            if (depth == 0 && peek().newline_before && starts_declaration(peek().kind)) return;
            if (depth == 0 && check(TokenKind::RBrace)) return;
            if (check(TokenKind::LBrace)) depth++;
            if (check(TokenKind::RBrace)) depth--;
            advance();
        }
    }

    // Go's rule: a newline ends a statement. A line ending in an operator never gets
    // here, because the expression parser carries on to the next line first.
    bool Parser::at_statement_end() const {
        return check(TokenKind::Semicolon) || check(TokenKind::RBrace) || check(TokenKind::EndOfFile) ||
               peek().newline_before;
    }

    void Parser::expect_statement_end() {
        if (match(TokenKind::Semicolon) || at_statement_end() || check(TokenKind::Error)) return;
        diags_.error("expected-line-end", std::format("Expected a new line or ';' but found '{}' instead", peek().text), peek().location);
    }

    // ---- Declarations ----------------------------------------------------------------

    std::vector<ast::Attribute> Parser::parse_attributes() {
        std::vector<ast::Attribute> attrs;

        while (peek().kind == TokenKind::Hash && peek(1).kind == TokenKind::LParen) {
            advance();
            advance();
            do {
                std::string_view name;
                ast::Ptr<ast::TypeExpr> type;
                ast::Ptr<ast::Expr> value;

                const Token &name_token = peek();
                if (!expect(TokenKind::Identifier, "an attribute name")) break;
                name = name_token.text;
                if (match(TokenKind::Colon)) {
                    if (match(TokenKind::At)) {
                        type = parse_type();
                    } else {
                        value = parse_expression();
                    }
                }
                attrs.push_back(ast::Attribute{
                    .name = name,
                    .value = std::move(value),
                    .type = std::move(type),
                    .location = name_token.location,

                });
                if (!match(TokenKind::Comma)) break;
            } while (peek().kind != TokenKind::RParen && peek().kind != TokenKind::EndOfFile);

            expect(TokenKind::RParen, "a ')'");
        }

        return attrs;
    }

    ast::Import Parser::parse_import() {
        ast::Import import{.location = advance().location}; // the import

        const Token &path = peek();
        if (!expect(TokenKind::String, "a module path such as \"esl/io\"")) return import;
        import.path = path.text.substr(1, path.text.size() - 2); // without the quotes
        import.path_location = path.location;

        if (match(TokenKind::As)) {
            const Token &alias = peek();
            if (expect(TokenKind::Identifier, "a name after 'as'")) {
                import.alias = alias.text;
                import.alias_location = alias.location;
            }
        }
        expect_statement_end();
        return import;
    }

    ast::Ptr<ast::Decl> Parser::parse_declaration(std::vector<ast::Attribute> attributes) {
        const bool is_pub = match(TokenKind::Pub);
        const Token &keyword = peek();
        ast::Ptr<ast::Decl> decl;

        switch (keyword.kind) {
            case TokenKind::Funct:
                advance();
                decl = parse_function();
                break;
            case TokenKind::Struct:
                advance();
                decl = parse_struct();
                break;
            case TokenKind::Enum:
                advance();
                decl = parse_enum();
                break;
            case TokenKind::Interface:
                advance();
                decl = parse_interface();
                break;
            case TokenKind::Extend:
                if (is_pub) diags_.error("pub-extend", "'extend' can't be marked 'pub'; mark the functions inside it 'pub' instead", keyword.location);
                advance();
                decl = parse_extend();
                break;
            case TokenKind::Alias:
                advance();
                decl = parse_alias();
                break;
            case TokenKind::Var:
                diags_.error("top-level-var", "Use 'global' for a variable outside a function", keyword.location);
                [[fallthrough]];
            case TokenKind::Global:
            case TokenKind::Const:
                advance();
                decl = parse_var_decl();
                break;
            case TokenKind::Import:
                diags_.error("late-import", "Imports must come before declarations", keyword.location);
                parse_import();
                return nullptr;
            default:
                diags_.error("expected-declaration", std::format("Expected a declaration (funct, struct, interface, extend, alias, global or const) "
                                         "but found '{}' instead",
                                         keyword.text),
                             keyword.location);
                return nullptr;
        }

        if (!decl) return nullptr;
        decl->is_pub = is_pub;
        decl->attributes = std::move(attributes);
        return decl;
    }

    // funct<T: Shape> name(params) @ReturnType  then  { body },  = expression,  or nothing (declared only)
    ast::Ptr<ast::FunctionDecl> Parser::parse_function() {
        auto func = std::make_unique<ast::FunctionDecl>(previous().location); // the funct
        const auto errors = diags_.error_count();

        func->generic_params = parse_generic_params();
        if (diags_.error_count() > errors) return nullptr;

        const Token &name = peek();
        if (check(TokenKind::At)) {
            diags_.error("misplaced-return-type", "The return type goes after the parameters: funct name(a @i32) @i32", name.location);
            return nullptr;
        }
        if (!expect(TokenKind::Identifier, "a function name")) return nullptr;
        func->name = name.text;
        func->name_location = name.location;

        if (check(TokenKind::Lt)) {
            diags_.report(Diagnostic::error("misplaced-types", "A function's types go straight after funct")
                              .primary(peek().location)
                              .suggest(std::format("write it as funct<T> {}(...)", func->name)));
            return nullptr;
        }
        if (!expect(TokenKind::LParen, "'(' after the function name")) return nullptr;
        func->params = parse_params(func->is_c_variadic);
        if (diags_.error_count() > errors) return nullptr;

        if (match(TokenKind::At)) {
            func->return_type = parse_type();
            if (!func->return_type) return nullptr;
        } else if (check(TokenKind::Fails)) {
            func->return_type = parse_fails(nullptr, peek().location); // funct save() fails IoError
            if (!func->return_type) return nullptr;
        }

        if (check(TokenKind::LBrace)) {
            func->body = parse_block();
            if (!func->body) return nullptr;
        } else if (match(TokenKind::Eq)) {
            func->body = parse_expression_body();
            if (!func->body) return nullptr;
            func->has_expression_body = true;
            expect_statement_end();
        } else {
            expect_statement_end(); // declared only: funct puts(s @*u8) @i32;
        }

        if (func->is_c_variadic && func->body) {
            diags_.error("bare-variadic", std::format("'{}' has a body, so it can't use a bare '...'; give it a type instead, as in "
                                     "args ...@i32",
                                     func->name),
                         name.location);
        }
        return func;
    }

    ast::Ptr<ast::StructDecl> Parser::parse_struct() {
        auto decl = std::make_unique<ast::StructDecl>(previous().location); // the struct

        const Token &name = peek();
        if (!expect(TokenKind::Identifier, "a struct name")) return nullptr;
        decl->name = name.text;
        decl->name_location = name.location;

        const auto errors = diags_.error_count();
        decl->generic_params = parse_generic_params();
        if (diags_.error_count() > errors) return nullptr;

        // struct Handle;  (opaque: declared without fields)
        if (!check(TokenKind::LBrace)) {
            decl->is_opaque = true;
            expect_statement_end();
            return decl;
        }
        advance();

        // Fields are separated by commas or new lines
        while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
            ast::StructDecl::Field field;
            field.is_pub = match(TokenKind::Pub);
            field.is_const = match(TokenKind::Const);

            const Token &field_name = peek();
            if (!expect(TokenKind::Identifier, "a field name")) return nullptr;
            field.name = field_name.text;
            field.location = field_name.location;

            if (!expect(TokenKind::At, "'@' and the field's type")) return nullptr;
            field.type = parse_type();
            if (!field.type) return nullptr;
            if (match(TokenKind::Eq)) {
                field.default_value = parse_expression();
                if (!field.default_value) return nullptr;
            }
            decl->fields.push_back(std::move(field));

            if (!match(TokenKind::Comma) && !check(TokenKind::RBrace) && !peek().newline_before) {
                diags_.error("unexpected-token", std::format("Expected ',' or a new line but found '{}' instead", peek().text), peek().location);
                return nullptr;
            }
        }

        if (!expect(TokenKind::RBrace, "'}' to close the struct")) return nullptr;
        return decl;
    }

    // enum Direction { North, East, South, West }    enum Code @u8 { Ok = 0, Missing = 4 }
    ast::Ptr<ast::EnumDecl> Parser::parse_enum() {
        auto decl = std::make_unique<ast::EnumDecl>(previous().location); // the enum

        const Token &name = peek();
        if (!expect(TokenKind::Identifier, "an enum name")) return nullptr;
        decl->name = name.text;
        decl->name_location = name.location;

        if (match(TokenKind::At)) {
            decl->backing = parse_type();
            if (!decl->backing) return nullptr;
        }
        if (!expect(TokenKind::LBrace, "'{' and the enum's members")) return nullptr;

        // Members are separated by commas or new lines
        while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
            ast::EnumDecl::Member member;
            const Token &member_name = peek();
            if (!expect(TokenKind::Identifier, "a member name")) return nullptr;
            member.name = member_name.text;
            member.location = member_name.location;
            if (match(TokenKind::Eq)) {
                member.value = parse_expression();
                if (!member.value) return nullptr;
            }
            decl->members.push_back(std::move(member));

            if (!match(TokenKind::Comma) && !check(TokenKind::RBrace) && !peek().newline_before) {
                diags_.error("unexpected-token", std::format("Expected ',' or a new line but found '{}' instead", peek().text), peek().location);
                return nullptr;
            }
        }

        if (!expect(TokenKind::RBrace, "'}' to close the enum")) return nullptr;
        if (decl->members.empty()) {
            diags_.report(Diagnostic::error("empty-enum", std::format("'{}' has no members", decl->name))
                              .primary(decl->name_location)
                              .because("a value of it could never be made"));
        }
        return decl;
    }

    ast::Ptr<ast::InterfaceDecl> Parser::parse_interface() {
        auto decl = std::make_unique<ast::InterfaceDecl>(previous().location); // the interface

        const Token &name = peek();
        if (!expect(TokenKind::Identifier, "an interface name")) return nullptr;
        decl->name = name.text;
        decl->name_location = name.location;

        const auto errors = diags_.error_count();
        decl->generic_params = parse_generic_params();
        if (diags_.error_count() > errors) return nullptr;

        if (!parse_member_functions(decl->functions, "an interface")) return nullptr;

        for (const auto &function : decl->functions) {
            if (function->body) {
                diags_.error("interface-body", std::format("'{}' has a body, but functions in an interface only declare what to implement",
                                         function->name),
                             function->location);
            }
        }
        return decl;
    }

    ast::Ptr<ast::ExtendDecl> Parser::parse_extend() {
        auto decl = std::make_unique<ast::ExtendDecl>(previous().location); // the extend

        // extend Point  or  extend Circle: Shape  (type mode, so no @)
        if (check(TokenKind::Identifier) && peek(1).kind == TokenKind::Lt) {
            // extend Pair<A, B>: the names are new, standing for whatever types a Pair holds
            const Token &name = advance();
            auto named = std::make_unique<ast::NamedType>(name.location);
            named->path.push_back(name.text);
            decl->generic_params = parse_generic_params();
            for (const auto &param : decl->generic_params) {
                auto arg = std::make_unique<ast::NamedType>(param.location);
                arg->path.push_back(param.name);
                named->generic_args.push_back(std::move(arg));
            }
            decl->type = std::move(named);
        } else {
            decl->type = parse_type();
        }
        if (!decl->type) return nullptr;
        if (match(TokenKind::Colon)) {
            decl->interface = parse_type();
            if (!decl->interface) return nullptr;
        }

        if (!parse_member_functions(decl->functions, "extend")) return nullptr;
        return decl;
    }

    // The { ... } of an extend or interface: functions, each with its own attributes and pub.
    bool Parser::parse_member_functions(std::vector<ast::Ptr<ast::FunctionDecl>> &functions, std::string_view where) {
        if (!expect(TokenKind::LBrace, "'{'")) return false;

        while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
            const std::size_t start = pos_;

            auto attributes = parse_attributes();
            const bool is_pub = match(TokenKind::Pub);

            if (match(TokenKind::Funct)) {
                if (auto function = parse_function()) {
                    function->is_pub = is_pub;
                    function->attributes = std::move(attributes);
                    functions.push_back(std::move(function));
                    continue;
                }
            } else {
                diags_.error("expected-function", std::format("Only functions can go in {}; found '{}'", where, peek().text), peek().location);
            }

            synchronise();
            if (pos_ == start) advance(); // never get stuck on a token nothing can parse
        }

        return expect(TokenKind::RBrace, "'}' to close the block");
    }

    ast::Ptr<ast::AliasDecl> Parser::parse_alias() {
        auto decl = std::make_unique<ast::AliasDecl>(previous().location); // the alias

        const Token &name = peek();
        if (!expect(TokenKind::Identifier, "the alias's new name")) return nullptr;
        decl->name = name.text;
        decl->name_location = name.location;

        if (!expect(TokenKind::Eq, "'=' (as in alias int = @i32)")) return nullptr;

        if (match(TokenKind::At)) {
            decl->type = parse_type(); // alias int = @i32
            if (!decl->type) return nullptr;
        } else if (check(TokenKind::Identifier)) {
            auto target = parse_name(); // alias print = io::println
            if (!target) return nullptr;
            decl->target.reset(static_cast<ast::NameExpr *>(target.release())); // parse_name always makes a NameExpr
        } else {
            diags_.error("expected-type", std::format("Expected a type (@...) or a name but found '{}' instead", peek().text), peek().location);
            return nullptr;
        }

        expect_statement_end();
        return decl;
    }

    ast::Ptr<ast::VarDecl> Parser::parse_var_decl() {
        auto decl = std::make_unique<ast::VarDecl>(previous().location); // the global or const

        const auto errors = diags_.error_count();
        decl->variable = parse_variable();
        if (diags_.error_count() > errors) return nullptr;
        if (decl->variable.is_const && !decl->variable.value) {
            diags_.error("const-without-value", std::format("'{}' needs a value: a global is set where it's declared", decl->variable.name),
                         decl->variable.name_location);
            return nullptr;
        }
        decl->name = decl->variable.name;
        decl->name_location = decl->variable.name_location;

        expect_statement_end();
        return decl;
    }

    // <A, B> or <T: Shape + Printable>; nothing when there's no <
    std::vector<ast::GenericParam> Parser::parse_generic_params() {
        std::vector<ast::GenericParam> params;
        if (!match(TokenKind::Lt)) return params;

        do {
            ast::GenericParam param;
            const Token &name = peek();
            if (!expect(TokenKind::Identifier, "a type parameter name")) return params;
            param.name = name.text;
            param.location = name.location;

            if (match(TokenKind::Colon)) {
                do {
                    auto constraint = parse_type();
                    if (!constraint) return params;
                    param.constraints.push_back(std::move(constraint));
                } while (match(TokenKind::Plus));
            }
            params.push_back(std::move(param));
        } while (match(TokenKind::Comma));

        expect_closing_angle();
        return params;
    }

    // After the (, up to and including the ). Parameters: name @T, self, &self, name ...@T, and a bare ... last.
    std::vector<ast::Param> Parser::parse_params(bool &is_c_variadic, bool types_optional) {
        std::vector<ast::Param> params;

        while (!check(TokenKind::RParen) && !check(TokenKind::EndOfFile)) {
            if (match(TokenKind::Ellipsis)) {
                is_c_variadic = true;
                if (!check(TokenKind::RParen)) {
                    diags_.error("variadic-not-last", "'...' must be the last parameter", previous().location);
                    return params;
                }
                break;
            }

            ast::Param param;
            param.location = peek().location;
            param.by_reference = match(TokenKind::Amp);

            const Token &name = peek();
            if (!expect(TokenKind::Identifier, "a parameter name")) return params;
            param.name = name.text;
            param.name_location = name.location;

            if (param.name == "self") {
                param.is_self = true;
                if (match(TokenKind::At)) {
                    diags_.error("typed-self", "'self' has no type: it's always the type being extended", previous().location);
                    parse_type(); // skip it, so the rest of the list still parses
                }
            } else {
                if (param.by_reference) diags_.error("reference-param", "'&' is only for '&self'; use a pointer type such as @*i32", param.location);
                param.is_variadic = match(TokenKind::Ellipsis); // nums ...@i32

                const bool type_left_out = types_optional && !param.is_variadic && !check(TokenKind::At);
                if (!type_left_out) {
                    if (!expect(TokenKind::At, "'@' and the parameter's type")) return params;
                    param.type = parse_type();
                    if (!param.type) return params;
                }
            }

            if (!params.empty() && params.back().is_variadic) {
                diags_.error("variadic-not-last", std::format("'{}' comes after '{}', but a ... parameter must be the last one", param.name,
                                         params.back().name),
                             param.location);
            }
            params.push_back(std::move(param));

            if (!match(TokenKind::Comma)) break;
        }

        expect(TokenKind::RParen, "')' or ','");
        return params;
    }

    // ---- Statements ------------------------------------------------------------------

    ast::Ptr<ast::Stmt> Parser::parse_statement() {
        const Token &first = peek();

        // For statements that end at a newline or ';'. If that end is missing, the
        // statement is dropped so parse_block skips the rest of the line.
        auto finish = [&](ast::Ptr<ast::Stmt> stmt) -> ast::Ptr<ast::Stmt> {
            const auto errors = diags_.error_count();
            expect_statement_end();
            if (diags_.error_count() > errors) return nullptr;
            return stmt;
        };

        switch (first.kind) {
            case TokenKind::LBrace:
                return parse_block();

            case TokenKind::Global:
                diags_.error("local-global", "'global' is only allowed at the top level; use 'var' inside a function", first.location);
                [[fallthrough]];
            case TokenKind::Var:
            case TokenKind::Const: {
                advance();
                const auto errors = diags_.error_count();
                if (check(TokenKind::LParen)) {
                    auto unpack = parse_unpack(first);
                    if (!unpack || diags_.error_count() > errors) return nullptr;
                    return finish(std::move(unpack));
                }
                auto var = std::make_unique<ast::VarStmt>(first.location);
                var->variable = parse_variable();
                if (diags_.error_count() > errors) return nullptr;
                return finish(std::move(var));
            }

            case TokenKind::If:
                advance();
                return parse_if();
            case TokenKind::While:
                advance();
                return parse_while();
            case TokenKind::For:
                advance();
                return parse_for();
            case TokenKind::Switch: {
                // on its own line: it runs a case, and gives no value
                auto statement = std::make_unique<ast::ExprStmt>(first.location);
                advance();
                auto switch_expr = parse_switch();
                if (!switch_expr) return nullptr;
                switch_expr->is_statement = true;
                switch_expr->span = first.location;
                statement->expr = std::move(switch_expr);
                return statement;
            }
            case TokenKind::Return:
                advance();
                return parse_return();
            case TokenKind::Fail: {
                advance();
                auto statement = std::make_unique<ast::FailStmt>(first.location);
                statement->error = parse_expression();
                if (!statement->error) return nullptr;
                const auto errors = diags_.error_count();
                expect_statement_end();
                if (diags_.error_count() > errors) return nullptr;
                return statement;
            }
            case TokenKind::Defer:
                advance();
                return parse_defer();

            case TokenKind::Break:
                advance();
                return finish(std::make_unique<ast::BreakStmt>(first.location));
            case TokenKind::Continue:
                advance();
                return finish(std::make_unique<ast::ContinueStmt>(first.location));

            default:
                break;
        }

        // Anything else starts with an expression: a call on its own, or an assignment.
        auto expr = parse_expression();
        if (!expr) return nullptr;

        const Token &op = peek();
        switch (op.kind) {
            case TokenKind::Eq:
            case TokenKind::PlusEq:
            case TokenKind::MinusEq:
            case TokenKind::StarEq:
            case TokenKind::SlashEq:
            case TokenKind::PercentEq:
            case TokenKind::AmpEq:
            case TokenKind::PipeEq:
            case TokenKind::CaretEq:
            case TokenKind::LtLtEq:
            case TokenKind::GtGtEq: {
                advance();
                auto assign = std::make_unique<ast::AssignStmt>(op.location);
                assign->op = op.kind;
                assign->target = std::move(expr);
                assign->value = parse_expression();
                if (!assign->value) return nullptr;
                return finish(std::move(assign));
            }
            default: {
                auto statement = std::make_unique<ast::ExprStmt>(first.location);
                statement->expr = std::move(expr);
                return finish(std::move(statement));
            }
        }
    }

    ast::Ptr<ast::BlockStmt> Parser::parse_block() {
        auto block = std::make_unique<ast::BlockStmt>(peek().location);
        if (!expect(TokenKind::LBrace, "'{'")) return nullptr;

        while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
            if (match(TokenKind::Semicolon)) continue; // a ';' on its own

            const std::size_t start = pos_;
            if (auto statement = parse_statement()) {
                block->statements.push_back(std::move(statement));
                continue;
            }

            // After an error, skip to the next line (or ';' or '}') and carry on, so
            // one mistake gives one error. Braces opened on the way are skipped whole,
            // including any the broken statement already opened, as in @Point { x 3 }.
            int depth = 0;
            for (std::size_t i = start; i < pos_; i++) {
                if (tokens_[i].kind == TokenKind::LBrace) depth++;
                if (tokens_[i].kind == TokenKind::RBrace) depth--;
            }
            depth = std::max(depth, 0);
            while (!check(TokenKind::EndOfFile)) {
                if (depth == 0 && (check(TokenKind::RBrace) || (pos_ > start && peek().newline_before))) break;
                if (depth > 0 && peek().newline_before && starts_statement(peek().kind)) break; // a { that never closed
                if (depth == 0 && match(TokenKind::Semicolon)) break;
                if (check(TokenKind::LBrace)) depth++;
                if (check(TokenKind::RBrace)) depth--;
                advance();
            }
        }

        if (!expect(TokenKind::RBrace, "'}' to close the block")) return nullptr;
        return block;
    }

    ast::Ptr<ast::Stmt> Parser::parse_if() {
        auto statement = std::make_unique<ast::IfStmt>(previous().location); // the if

        statement->condition = parse_expression();
        if (!statement->condition) return nullptr;

        statement->then_branch = parse_block();
        if (!statement->then_branch) return nullptr;

        if (match(TokenKind::Else)) {
            if (match(TokenKind::If)) {
                statement->else_branch = parse_if();
            } else {
                statement->else_branch = parse_block();
            }
            if (!statement->else_branch) return nullptr;
        }
        return statement;
    }

    ast::Ptr<ast::Stmt> Parser::parse_while() {
        auto loop = std::make_unique<ast::WhileStmt>(previous().location); // the while

        loop->condition = parse_expression();
        if (!loop->condition) return nullptr;

        loop->body = parse_block();
        if (!loop->body) return nullptr;
        return loop;
    }

    // for i in 0..10 by 2 { }    for x in list { }    for i, &x in list { }
    ast::Ptr<ast::Stmt> Parser::parse_for() {
        auto loop = std::make_unique<ast::ForStmt>(previous().location); // the for

        const Token *amp = match(TokenKind::Amp) ? &previous() : nullptr;
        auto first = parse_loop_name(&loop->parts);
        if (!first) return nullptr;
        if (match(TokenKind::Comma)) {
            if (amp) {
                diags_.report(Diagnostic::error("ref-index", "The position can't be taken with &")
                                  .primary(amp->location)
                                  .because("it's a number counted by the loop, not part of the list")
                                  .fix("remove the &", {Edit{amp->location, ""}}));
            }
            if (!loop->parts.empty()) {
                diags_.report(Diagnostic::error("expected-name", "The position comes first, as one name: for i, (a, b) in ...")
                                  .primary(first->location));
                return nullptr;
            }
            loop->index = first;
            amp = match(TokenKind::Amp) ? &previous() : nullptr;
            loop->by_reference = amp != nullptr;
            auto second = parse_loop_name(&loop->parts);
            if (!second) return nullptr;
            loop->value = *second;
        } else {
            loop->value = *first;
            loop->by_reference = amp != nullptr;
        }

        if (!expect(TokenKind::In, "'in'")) return nullptr;
        loop->iterable = parse_expression();
        if (!loop->iterable) return nullptr;

        if (match(TokenKind::DotDot) || match(TokenKind::DotDotEq)) {
            const Token &dots = previous();
            loop->inclusive = dots.kind == TokenKind::DotDotEq;
            loop->range_end = parse_expression();
            if (!loop->range_end) return nullptr;
            if (check(TokenKind::Identifier) && peek().text == "by") {
                advance();
                loop->step = parse_expression();
                if (!loop->step) return nullptr;
            }
            if (loop->index) {
                diags_.report(Diagnostic::error("range-position", "A range has no positions, only numbers")
                                  .primary(loop->index->location)
                                  .because(std::format("'{}' already counts through the range", loop->value.name)));
            }
            if (amp) {
                diags_.report(Diagnostic::error("ref-range", "The numbers of a range can't be taken with &")
                                  .primary(amp->location)
                                  .because("they're made by the loop; there's nothing to change")
                                  .fix("remove the &", {Edit{amp->location, ""}}));
            }
        }

        loop->body = parse_block();
        if (!loop->body) return nullptr;
        return loop;
    }

    std::optional<ast::LoopName> Parser::parse_loop_name(std::vector<ast::LoopName> *parts) {
        // for (name, age) in people: a name for each part of each tuple
        if (parts && check(TokenKind::LParen)) {
            const SourceLocation open = advance().location;
            do {
                if (!expect(TokenKind::Identifier, "a name for each part")) return std::nullopt;
                parts->push_back(ast::LoopName{.name = previous().text, .location = previous().location});
            } while (match(TokenKind::Comma));
            if (!expect(TokenKind::RParen, "')' after the names")) return std::nullopt;
            return ast::LoopName{.name = "", .location = open};
        }
        if (!expect(TokenKind::Identifier, "a name for each value")) return std::nullopt;
        return ast::LoopName{.name = previous().text, .location = previous().location};
    }

    ast::Ptr<ast::Stmt> Parser::parse_return() {
        auto statement = std::make_unique<ast::ReturnStmt>(previous().location); // the return

        if (!at_statement_end()) {
            statement->value = parse_expression();
            if (!statement->value) return nullptr;
        }

        const auto errors = diags_.error_count();
        expect_statement_end();
        if (diags_.error_count() > errors) return nullptr;
        return statement;
    }

    ast::Ptr<ast::Stmt> Parser::parse_defer() {
        auto statement = std::make_unique<ast::DeferStmt>(previous().location); // the defer

        // defer { ... } or defer and one statement; parse_statement handles both
        statement->body = parse_statement();
        if (!statement->body) return nullptr;
        return statement;
    }

    // var (q, r) = divide(7, 2); the var or const is already taken
    ast::Ptr<ast::Stmt> Parser::parse_unpack(const Token &keyword) {
        auto unpack = std::make_unique<ast::UnpackStmt>(keyword.location);
        advance(); // (
        do {
            if (!expect(TokenKind::Identifier, "a name for each part")) return nullptr;
            ast::Variable variable;
            variable.name = previous().text;
            variable.name_location = previous().location;
            variable.is_const = keyword.kind == TokenKind::Const;
            unpack->variables.push_back(std::move(variable));
        } while (match(TokenKind::Comma));
        if (!expect(TokenKind::RParen, "')' after the names")) return nullptr;
        if (!expect(TokenKind::Eq, "'=' and the tuple to take apart")) return nullptr;
        unpack->value = parse_expression();
        if (!unpack->value) return nullptr;
        return unpack;
    }

    ast::Variable Parser::parse_variable() {
        ast::Variable variable;
        variable.is_const = previous().kind == TokenKind::Const; // the keyword just consumed

        const Token &name = peek();
        if (!expect(TokenKind::Identifier, "a variable name")) return variable;
        variable.name = name.text;
        variable.name_location = name.location;

        if (match(TokenKind::At)) {
            variable.type = parse_type();
            if (!variable.type) return variable;
        }
        if (match(TokenKind::Eq)) {
            variable.value = parse_expression();
            if (!variable.value) return variable;
        }

        // a local const may get its value later, once: const label @str
        if (!variable.type && !variable.value)
            diags_.error("untyped-variable", std::format("'{}' needs a type or a value", name.text), name.location);
        return variable;
    }

    // ---- Expressions -----------------------------------------------------------------

    ast::Ptr<ast::Expr> Parser::parse_expression(int min_precedence) {
        auto lhs = parse_unary();
        if (!lhs) return nullptr;
        const SourceLocation start = lhs->span;

        while (true) {
            const Token &op = peek();
            const int precedence = binary_precedence(op.kind);
            // An operator at the start of a line begins a new statement (see at_statement_end).
            if (precedence < min_precedence || op.newline_before) break;

            if (precedence == comparison_precedence && is_comparison(*lhs)) {
                diags_.error("chained-comparison", "Comparisons can't be chained; use && to combine them", op.location);
            }
            advance();

            // s is Circle: a type on the right
            if (op.kind == TokenKind::Is) {
                auto is = std::make_unique<ast::IsExpr>(op.location);
                is->value = std::move(lhs);
                is->type = parse_type();
                if (!is->type) return nullptr;
                set_span(*is, start);
                lhs = std::move(is);
                continue;
            }

            // + 1 makes operators of the same level group to the left: a - b - c is (a - b) - c
            auto rhs = parse_expression(precedence + 1);
            if (!rhs) return nullptr;

            auto binary = std::make_unique<ast::BinaryExpr>(op.location);
            binary->op = op.kind;
            binary->lhs = std::move(lhs);
            binary->rhs = std::move(rhs);
            set_span(*binary, start);
            lhs = std::move(binary);
        }

        // found else -1, the loosest of all. Only on the same line, and never before =, so a
        // switch's else = ... on the next case is left alone.
        if (min_precedence == 0 && check(TokenKind::Else) && !peek().newline_before && peek(1).kind != TokenKind::Eq) {
            auto fallback = std::make_unique<ast::ElseExpr>(advance().location);
            fallback->value = std::move(lhs);
            if (match(TokenKind::As)) { // else as e { ... }
                const Token &name = peek();
                if (!expect(TokenKind::Identifier, "a name after 'as'")) return nullptr;
                fallback->name = name.text;
                fallback->name_location = name.location;
                if (!check(TokenKind::LBrace)) {
                    diags_.error("unexpected-token", std::format("Expected '{{' after else as {} but found '{}' instead", name.text, peek().text),
                                 peek().location);
                    return nullptr;
                }
            }
            if (check(TokenKind::LBrace)) {
                fallback->block = parse_block();
                if (!fallback->block) return nullptr;
            } else {
                fallback->fallback = parse_expression();
                if (!fallback->fallback) return nullptr;
            }
            set_span(*fallback, start);
            return fallback;
        }
        return lhs;
    }

    ast::Ptr<ast::Expr> Parser::parse_unary() {
        const Token &op = peek();
        const SourceLocation start = op.location;
        switch (op.kind) {
            case TokenKind::Try: {
                advance();
                auto attempt = std::make_unique<ast::TryExpr>(op.location);
                attempt->value = parse_unary();
                if (!attempt->value) return nullptr;
                set_span(*attempt, start);
                return attempt;
            }
            case TokenKind::Minus:
            case TokenKind::Bang:
            case TokenKind::Tilde:
            case TokenKind::Star:
            case TokenKind::Amp: {
                advance();
                auto unary = std::make_unique<ast::UnaryExpr>(op.location);
                unary->op = op.kind;
                unary->operand = parse_unary(); // -(-x), *(*p)
                if (!unary->operand) return nullptr;
                set_span(*unary, start);
                return unary;
            }
            default: {
                auto primary = parse_primary();
                if (!primary) return nullptr;
                set_span(*primary, start);
                return parse_postfix(std::move(primary));
            }
        }
    }

    ast::Ptr<ast::Expr> Parser::parse_postfix(ast::Ptr<ast::Expr> expr) {
        const SourceLocation start = expr->span; // a.b(c)[d] all starts where a does
        while (!peek().newline_before) {
            const SourceLocation at = peek().location;

            if (match(TokenKind::LParen)) {
                auto call = std::make_unique<ast::CallExpr>(at);
                call->callee = std::move(expr);
                if (!parse_arguments(call->args)) return nullptr;
                set_span(*call, start);
                expr = std::move(call);
            } else if (match(TokenKind::Dot)) {
                const Token &member = peek();
                if (!match(TokenKind::Integer) && !expect(TokenKind::Identifier, "a name after '.'")) return nullptr; // pair.0
                auto access = std::make_unique<ast::MemberExpr>(at);
                access->object = std::move(expr);
                access->member = member.text;
                access->member_location = member.location;
                set_span(*access, start);
                expr = std::move(access);
            } else if (match(TokenKind::LBracket)) {
                ast::Ptr<ast::Expr> from;
                if (!check(TokenKind::DotDot) && !check(TokenKind::DotDotEq)) {
                    from = parse_expression();
                    if (!from) return nullptr;
                }
                // a[1..3]: the part from 1 up to 3
                if (match(TokenKind::DotDot) || match(TokenKind::DotDotEq)) {
                    auto slice = std::make_unique<ast::SliceExpr>(at);
                    slice->inclusive = previous().kind == TokenKind::DotDotEq;
                    slice->object = std::move(expr);
                    slice->from = std::move(from);
                    if (!check(TokenKind::RBracket) || slice->inclusive) {
                        slice->to = parse_expression();
                        if (!slice->to) return nullptr;
                    }
                    if (!expect(TokenKind::RBracket, "']' after the range")) return nullptr;
                    set_span(*slice, start);
                    expr = std::move(slice);
                    continue;
                }
                auto index = std::make_unique<ast::IndexExpr>(at);
                index->object = std::move(expr);
                index->index = std::move(from);
                if (!expect(TokenKind::RBracket, "']' after the index")) return nullptr;
                set_span(*index, start);
                expr = std::move(index);
            } else {
                break;
            }
        }
        return expr;
    }

    ast::Ptr<ast::Expr> Parser::parse_primary() {
        const Token &token = peek();
        const SourceLocation at = token.location;

        switch (token.kind) {
            case TokenKind::Integer: {
                advance();
                auto literal = std::make_unique<ast::IntegerExpr>(at);
                literal->text = token.text;
                return literal;
            }
            case TokenKind::Float: {
                advance();
                auto literal = std::make_unique<ast::FloatExpr>(at);
                literal->text = token.text;
                return literal;
            }
            case TokenKind::String: {
                advance();
                auto literal = std::make_unique<ast::StringExpr>(at);
                literal->text = token.text;
                return literal;
            }
            case TokenKind::FString:
                advance();
                return parse_format_string(token);
            case TokenKind::Char: {
                advance();
                auto literal = std::make_unique<ast::CharExpr>(at);
                literal->text = token.text;
                return literal;
            }
            case TokenKind::True:
            case TokenKind::False: {
                advance();
                auto literal = std::make_unique<ast::BoolExpr>(at);
                literal->value = token.kind == TokenKind::True;
                return literal;
            }
            case TokenKind::Null:
                advance();
                return std::make_unique<ast::NullExpr>(at);

            case TokenKind::Identifier:
                return parse_name();

            case TokenKind::Sizeof: {
                advance();
                if (!expect(TokenKind::At, "a type such as @i64 after sizeof")) return nullptr;
                auto size = std::make_unique<ast::SizeofExpr>(at);
                size->type = parse_type();
                if (!size->type) return nullptr;
                return size;
            }

            case TokenKind::At:
                advance();
                return parse_typed_value();
            case TokenKind::If:
                advance();
                return parse_if_expr();
            case TokenKind::Switch:
                advance();
                return parse_switch();
            case TokenKind::Funct:
                advance();
                return parse_lambda();
            case TokenKind::LParen:
                advance();
                return parse_paren();
            case TokenKind::LBrace:
                advance();
                return parse_init_list(nullptr);

            case TokenKind::Error: // the lexer already reported it
                advance();
                return nullptr;

            default:
                diags_.error("expected-expression", std::format("Expected an expression but found '{}' instead", token.text), at);
                return nullptr;
        }
    }

    namespace {
        bool is_known_escape(char letter) {
            return letter == 'n' || letter == 't' || letter == 'r' || letter == '0' || letter == '\\' || letter == '\'' ||
                   letter == '"';
        }

        // Where the } that closes the { at open is. Brackets inside nest, and quoted text is
        // skipped, so f"{greet("}")}" closes at the last }. npos if it never closes.
        std::size_t closing_brace(std::string_view text, std::size_t open) {
            int depth = 0;
            for (std::size_t i = open; i < text.size(); ++i) {
                const char c = text[i];
                if (c == '"' || c == '\'') {
                    for (++i; i < text.size() && text[i] != c; ++i)
                        if (text[i] == '\\') ++i;
                } else if (c == '{') {
                    ++depth;
                } else if (c == '}' && --depth == 0) {
                    return i;
                }
            }
            return std::string_view::npos;
        }

        // The : before a format such as .2, if there is one. Not one of a ::, and not one inside
        // brackets or quotes.
        std::size_t format_colon(std::string_view inside) {
            int depth = 0;
            for (std::size_t i = 0; i < inside.size(); ++i) {
                const char c = inside[i];
                if (c == '"' || c == '\'') {
                    for (++i; i < inside.size() && inside[i] != c; ++i)
                        if (inside[i] == '\\') ++i;
                } else if (c == '(' || c == '[' || c == '{') {
                    ++depth;
                } else if (c == ')' || c == ']' || c == '}') {
                    --depth;
                } else if (c == ':' && depth == 0) {
                    if (i + 1 < inside.size() && inside[i + 1] == ':') {
                        ++i; // Point::origin
                        continue;
                    }
                    return i;
                }
            }
            return std::string_view::npos;
        }

        SourceLocation at_offset(SourceLocation start, std::size_t offset, std::size_t length) {
            start.column += static_cast<std::uint32_t>(offset);
            start.length = static_cast<std::uint32_t>(length);
            return start;
        }
    } // namespace

    ast::Ptr<ast::Expr> Parser::parse_lone_expression() {
        auto expr = parse_expression();
        if (expr && !check(TokenKind::EndOfFile)) {
            diags_.report(Diagnostic::error("one-value", "Only one value fits between { and }")
                              .primary(peek().location, "this is more")
                              .suggest("put each value in its own { }"));
            return nullptr;
        }
        return expr;
    }

    // f"sum is {a + b}": text parts and value parts, in order. The f-string is on one line, so
    // a place in it is its column plus how far in it is.
    ast::Ptr<ast::Expr> Parser::parse_format_string(const Token &token) {
        auto format = std::make_unique<ast::FormatExpr>(token.location);
        format->span = token.location;
        const std::string_view text = token.text;
        const std::size_t end = text.size() - 1; // the closing quote

        std::string pending; // the text so far, since the last value
        auto finish_text = [&] {
            if (pending.empty()) return;
            format->parts.push_back(ast::FormatExpr::Part{.text = std::move(pending)});
            pending.clear();
        };

        std::size_t i = 2; // after f"
        while (i < end) {
            const char c = text[i];
            const char next = i + 1 < end ? text[i + 1] : '\0';

            if (c == '\\') {
                if (!is_known_escape(next))
                    diags_.error("unknown-escape", std::format("Unknown escape '\\{}'", next), at_offset(token.location, i, 2));
                pending += unescape(text.substr(i, 2));
                i += 2;
            } else if ((c == '{' && next == '{') || (c == '}' && next == '}')) {
                pending += c; // {{ and }} are a { and a } in the text
                i += 2;
            } else if (c == '}') {
                diags_.report(Diagnostic::error("lone-brace", "A } on its own in an f-string")
                                  .primary(at_offset(token.location, i, 1), "there's no { before it")
                                  .fix("write }} for a } in the text", {Edit{at_offset(token.location, i, 1), "}}"}}));
                ++i;
            } else if (c == '{') {
                const std::size_t close = closing_brace(text.substr(0, end), i);
                if (close == std::string_view::npos) break; // the lexer already said it's missing
                finish_text();
                const SourceLocation inside_at = at_offset(token.location, i + 1, close - i - 1);
                parse_format_value(*format, text.substr(i + 1, close - i - 1), inside_at);
                i = close + 1;
            } else {
                pending += c;
                ++i;
            }
        }
        finish_text();
        return format;
    }

    // The a + b:.2 between { and }
    void Parser::parse_format_value(ast::FormatExpr &format, std::string_view inside, SourceLocation at) {
        ast::FormatExpr::Part part;

        const std::size_t colon = format_colon(inside);
        std::string_view code = inside.substr(0, colon);
        if (colon != std::string_view::npos) {
            const std::string_view spec = inside.substr(colon + 1);
            part.format_location = at_offset(at, colon, spec.size() + 1);

            // [< > or ^][0][width][.decimals], as in {x:>8.2}
            std::size_t i = 0;
            const auto digits = [&] {
                const std::size_t start = i;
                while (i < spec.size() && spec[i] >= '0' && spec[i] <= '9' && i - start < 3) ++i;
                return spec.substr(start, i - start);
            };
            if (i < spec.size() && (spec[i] == '<' || spec[i] == '>' || spec[i] == '^')) part.align = spec[i++];
            if (i + 1 < spec.size() && spec[i] == '0' && spec[i + 1] >= '0' && spec[i + 1] <= '9') {
                part.zeros = true;
                ++i;
            }
            if (const std::string_view width = digits(); !width.empty()) part.width = static_cast<std::uint32_t>(std::stoul(std::string(width)));
            bool fine = part.width || i < spec.size();
            if (i < spec.size() && spec[i] == '.') {
                ++i;
                const std::string_view decimals = digits();
                if (decimals.empty()) fine = false;
                else part.decimals = static_cast<std::uint32_t>(std::stoul(std::string(decimals)));
            }
            if (!fine || i != spec.size()) {
                diags_.report(Diagnostic::error("bad-format", std::format("'{}' isn't a format", spec))
                                  .primary(part.format_location)
                                  .because("a format is a width and decimals, as in {x:8.2}; {x:<8}, {x:>8} and {x:^8} align it, and "
                                           "{x:05} pads a number with zeros"));
                return;
            }
        }

        if (std::ranges::all_of(code, [](char c) { return c == ' ' || c == '\t'; })) {
            SourceLocation braces = at;
            braces.column -= 1;
            braces.length = static_cast<std::uint32_t>(inside.size() + 2);
            diags_.report(Diagnostic::error("empty-value", "There's nothing between { and }")
                              .primary(braces)
                              .suggest("put a value in, as in {x}, or write {{ for a { in the text"));
            return;
        }

        const auto errors = diags_.error_count();
        Lexer lexer(code, at, diags_);
        const std::vector<Token> tokens = lexer.tokenise();
        if (diags_.error_count() > errors) return;

        Parser parser(tokens, diags_);
        part.value = parser.parse_lone_expression();
        if (part.value) format.parts.push_back(std::move(part));
    }

    // funct(a @i32, b) @bool = a < b, or with a { } body. The funct is already consumed.
    ast::Ptr<ast::Expr> Parser::parse_lambda() {
        auto lambda = std::make_unique<ast::LambdaExpr>(previous().location);

        if (check(TokenKind::Identifier)) {
            diags_.error("nested-function",
                         std::format("A function can't be declared inside other code; make it a value instead: "
                                     "var {} = funct(...) {{ ... }}",
                                     peek().text),
                         peek().location);
            return nullptr;
        }
        if (!expect(TokenKind::LParen, "'(' after funct")) return nullptr;

        bool is_c_variadic = false;
        const auto errors = diags_.error_count();
        lambda->params = parse_params(is_c_variadic, true);
        if (diags_.error_count() > errors) return nullptr;
        if (is_c_variadic) {
            diags_.error("bare-variadic", "A lambda can't use a bare '...'; give it a type instead, as in args ...@i32",
                         lambda->location);
            return nullptr;
        }

        if (match(TokenKind::At)) {
            lambda->return_type = parse_type();
            if (!lambda->return_type) return nullptr;
        }

        // with &total, &count: a word only here, so with is still free as a name
        if (check(TokenKind::Identifier) && peek().text == "with" && peek(1).kind == TokenKind::Amp) {
            advance();
            do {
                if (!expect(TokenKind::Amp, "'&' and a name to share with the lambda")) return nullptr;
                const Token &name = peek();
                if (!expect(TokenKind::Identifier, "a name after '&'")) return nullptr;
                lambda->shared.push_back({name.text, name.location});
            } while (match(TokenKind::Comma));
        }

        if (match(TokenKind::Eq)) {
            lambda->body = parse_expression_body();
            lambda->has_expression_body = true;
        } else if (check(TokenKind::LBrace)) {
            lambda->body = parse_block();
        } else {
            expect(TokenKind::LBrace, "'{' or '=' and the lambda's body");
            return nullptr;
        }
        if (!lambda->body) return nullptr;
        return lambda;
    }

    ast::Ptr<ast::Stmt> Parser::parse_expression_body() {
        auto value = parse_expression();
        if (!value) return nullptr;

        auto block = std::make_unique<ast::BlockStmt>(value->location);
        auto ret = std::make_unique<ast::ReturnStmt>(value->location);
        ret->value = std::move(value);
        block->statements.push_back(std::move(ret));
        return block;
    }

    void Parser::set_span(ast::Expr &expr, const SourceLocation &start) {
        const SourceLocation &last = previous().location;
        expr.span = start;
        expr.span.length = 0; // across lines only the start is known
        if (last.line == start.line) expr.span.length = last.column + last.length - start.column;
    }

    ast::Ptr<ast::Expr> Parser::parse_name() {
        auto name = std::make_unique<ast::NameExpr>(peek().location);
        name->path.push_back(advance().text);

        while (match(TokenKind::ColonColon)) {
            const Token &part = peek();
            if (!expect(TokenKind::Identifier, "a name after '::'")) return nullptr;
            name->path.push_back(part.text);
        }

        if (check(TokenKind::Bang) && peek(1).kind == TokenKind::Lt) {
            advance();
            advance();
            do {
                auto arg = parse_type();
                if (!arg) return nullptr;
                name->generic_args.push_back(std::move(arg));
            } while (match(TokenKind::Comma));
            if (!expect_closing_angle()) return nullptr;
        }
        return name;
    }

    ast::Ptr<ast::Expr> Parser::parse_typed_value() {
        const SourceLocation at = previous().location; // the @
        auto type = parse_type();
        if (!type) return nullptr;

        if (match(TokenKind::LParen)) {
            auto construct = std::make_unique<ast::ConstructExpr>(at);
            construct->type = std::move(type);
            if (!parse_arguments(construct->args)) return nullptr;
            return construct;
        }
        if (match(TokenKind::LBrace)) {
            return parse_init_list(std::move(type));
        }
        // @List<Token>::new(): one of the type's functions
        if (const auto *named = ast::as<ast::NamedType>(type.get()); named && match(TokenKind::ColonColon)) {
            const Token &function = peek();
            if (!expect(TokenKind::Identifier, "a function's name after '::'")) return nullptr;
            auto name = std::make_unique<ast::NameExpr>(at);
            name->path = named->path;
            name->path.push_back(function.text);
            name->owner = std::move(type);
            set_span(*name, at);
            return name;
        }

        diags_.error("type-as-value", "A type here must be followed by (...) or {...}, as in @i64(0) or @Point { x: 1 }", peek().location);
        return nullptr;
    }

    ast::Ptr<ast::Expr> Parser::parse_if_expr() {
        auto result = std::make_unique<ast::IfExpr>(previous().location); // the if

        result->condition = parse_expression();
        if (!result->condition) return nullptr;

        if (!expect(TokenKind::LBrace, "'{' after the condition")) return nullptr;
        result->then_value = parse_expression();
        if (!result->then_value) return nullptr;
        if (!expect(TokenKind::RBrace, "'}' after the value")) return nullptr;

        if (!expect(TokenKind::Else, "'else' (an if used as a value needs one)")) return nullptr;
        if (match(TokenKind::If)) {
            result->else_value = parse_if_expr();
        } else {
            if (!expect(TokenKind::LBrace, "'{' after else")) return nullptr;
            result->else_value = parse_expression();
            if (result->else_value && !expect(TokenKind::RBrace, "'}' after the value")) return nullptr;
        }
        if (!result->else_value) return nullptr;
        return result;
    }

    // switch d { case North, South { ... }  case East = "e"  else { ... } }; the switch is already taken
    ast::Ptr<ast::SwitchExpr> Parser::parse_switch() {
        auto result = std::make_unique<ast::SwitchExpr>(previous().location);

        result->subject = parse_expression();
        if (!result->subject) return nullptr;
        if (!expect(TokenKind::LBrace, "'{' and the cases")) return nullptr;

        while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
            ast::SwitchCase arm;
            arm.location = peek().location;
            if (match(TokenKind::Case)) {
                do {
                    ast::CasePattern pattern;
                    pattern.value = parse_expression();
                    if (!pattern.value) return nullptr;
                    if (match(TokenKind::DotDot) || match(TokenKind::DotDotEq)) {
                        pattern.inclusive = previous().kind == TokenKind::DotDotEq;
                        pattern.range_end = parse_expression();
                        if (!pattern.range_end) return nullptr;
                    }
                    arm.patterns.push_back(std::move(pattern));
                } while (match(TokenKind::Comma));
                if (match(TokenKind::As)) {
                    arm.as_location = previous().location;
                    const Token &name = peek();
                    if (!expect(TokenKind::Identifier, "a name after 'as'")) return nullptr;
                    arm.name = name.text;
                    arm.name_location = name.location;
                }
            } else if (!match(TokenKind::Else)) {
                diags_.error("unexpected-token", std::format("Expected 'case' or 'else' but found '{}' instead", peek().text), peek().location);
                return nullptr;
            }

            if (match(TokenKind::Eq)) {
                arm.value = parse_expression();
                if (!arm.value) return nullptr;
            } else if (check(TokenKind::LBrace)) {
                arm.body = parse_block();
                if (!arm.body) return nullptr;
            } else {
                diags_.error("unexpected-token", std::format("Expected '{{' or '=' after the case but found '{}' instead", peek().text),
                             peek().location);
                return nullptr;
            }
            match(TokenKind::Semicolon); // case A = 1; case B = 2 on one line
            result->cases.push_back(std::move(arm));
        }

        if (!expect(TokenKind::RBrace, "'}' to close the switch")) return nullptr;
        result->closing_brace = previous().location;
        return result;
    }

    ast::Ptr<ast::Expr> Parser::parse_paren() {
        const SourceLocation at = previous().location; // the (
        auto first = parse_expression();
        if (!first) return nullptr;

        if (match(TokenKind::RParen)) return first; // just brackets: (a + b)

        auto tuple = std::make_unique<ast::TupleExpr>(at);
        tuple->elements.push_back(std::move(first));
        while (match(TokenKind::Comma)) {
            if (check(TokenKind::RParen)) break; // (a, b,)
            auto element = parse_expression();
            if (!element) return nullptr;
            tuple->elements.push_back(std::move(element));
        }
        if (!expect(TokenKind::RParen, "')' or ','")) return nullptr;
        return tuple;
    }

    ast::Ptr<ast::Expr> Parser::parse_init_list(ast::Ptr<ast::TypeExpr> type) {
        auto list = std::make_unique<ast::InitListExpr>(type ? type->location : previous().location);
        list->type = std::move(type);

        while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
            ast::InitListExpr::Element element;
            if (check(TokenKind::Identifier) && peek(1).kind == TokenKind::Colon) { // x: 1
                element.field = advance().text;
                advance();
            }
            element.value = parse_expression();
            if (!element.value) return nullptr;
            list->elements.push_back(std::move(element));

            if (!match(TokenKind::Comma)) break; // a comma after the last one is allowed
        }
        if (!expect(TokenKind::RBrace, "'}' or ','")) return nullptr;

        // { name: "kim", tags }: among named fields, a lone name is short for tags: tags
        const bool any_named = std::ranges::any_of(list->elements, [](const auto &element) { return !element.field.empty(); });
        for (auto &element : list->elements) {
            const auto *name = ast::as<ast::NameExpr>(element.value.get());
            if (any_named && element.field.empty() && name && name->path.size() == 1 && name->generic_args.empty())
                element.field = name->path[0];
        }
        return list;
    }

    bool Parser::parse_arguments(std::vector<ast::Ptr<ast::Expr>> &args) {
        while (!check(TokenKind::RParen) && !check(TokenKind::EndOfFile)) {
            auto arg = parse_expression();
            if (!arg) return false;
            args.push_back(std::move(arg));

            if (!match(TokenKind::Comma)) break; // a comma after the last one is allowed
        }
        return expect(TokenKind::RParen, "')' or ','");
    }

    // ---- Types -----------------------------------------------------------------------

    // A | B | C, or one type on its own
    // i32 fails ParseError | IoError: the value's type, then what it can fail with
    ast::Ptr<ast::TypeExpr> Parser::parse_type() {
        const SourceLocation at = peek().location;
        auto value = parse_union_type();
        if (!value || !check(TokenKind::Fails)) return value;
        return parse_fails(std::move(value), at);
    }

    // the fails is next; value is null when there's nothing else to give
    ast::Ptr<ast::TypeExpr> Parser::parse_fails(ast::Ptr<ast::TypeExpr> value, SourceLocation at) {
        advance();
        auto failing = std::make_unique<ast::FailsType>(at);
        failing->value = std::move(value);
        failing->error = parse_union_type();
        if (!failing->error) return nullptr;
        return failing;
    }

    ast::Ptr<ast::TypeExpr> Parser::parse_union_type() {
        const SourceLocation at = peek().location;
        auto first = parse_single_type();
        if (!first || !check(TokenKind::Pipe)) return first;
        auto parts = std::make_unique<ast::UnionType>(at);
        parts->parts.push_back(std::move(first));
        while (match(TokenKind::Pipe)) {
            auto part = parse_single_type();
            if (!part) return nullptr;
            parts->parts.push_back(std::move(part));
        }
        return parts;
    }

    ast::Ptr<ast::TypeExpr> Parser::parse_single_type() {
        const SourceLocation at = peek().location;

        if (match(TokenKind::Null)) return std::make_unique<ast::NullType>(at);

        // ?T, which is T | null; ?A | B is A | B | null either way
        if (match(TokenKind::Question)) {
            auto optional = std::make_unique<ast::OptionalType>(at);
            optional->value = parse_single_type();
            if (!optional->value) return nullptr;
            return optional;
        }

        // *T
        if (match(TokenKind::Star)) {
            auto pointer = std::make_unique<ast::PointerType>(at);
            pointer->pointee = parse_single_type(); // *A | B is (*A) | B
            if (!pointer->pointee) return nullptr;
            return pointer;
        }

        // []T and [4]T
        if (match(TokenKind::LBracket)) {
            if (match(TokenKind::RBracket)) {
                auto slice = std::make_unique<ast::SliceType>(at);
                slice->element = parse_single_type();
                if (!slice->element) return nullptr;
                return slice;
            }

            auto array = std::make_unique<ast::ArrayType>(at);
            const Token &length = peek();
            if (!expect(TokenKind::Integer, "an array length")) return nullptr;

            const auto value = integer_value(length.text);
            if (!value) {
                diags_.error("array-too-large", std::format("Array length '{}' is too large", length.text), length.location);
                return nullptr;
            }
            array->length = *value;

            if (!expect(TokenKind::RBracket, "']' after the array length")) return nullptr;
            array->element = parse_single_type();
            if (!array->element) return nullptr;
            return array;
        }

        // (A, B)
        if (match(TokenKind::LParen)) {
            auto tuple = std::make_unique<ast::TupleType>(at);
            do {
                auto element = parse_type();
                if (!element) return nullptr;
                tuple->elements.push_back(std::move(element));
            } while (match(TokenKind::Comma));

            if (!expect(TokenKind::RParen, "')' to close the tuple type")) return nullptr;
            return tuple;
        }

        // funct(i32, i32) bool
        if (match(TokenKind::Funct)) {
            auto function = std::make_unique<ast::FunctionType>(at);
            if (!expect(TokenKind::LParen, "'(' after funct")) return nullptr;
            while (!check(TokenKind::RParen) && !check(TokenKind::EndOfFile)) {
                auto param = parse_type();
                if (!param) return nullptr;
                function->params.push_back(std::move(param));
                if (!match(TokenKind::Comma)) break;
            }
            if (!expect(TokenKind::RParen, "')' or ','")) return nullptr;

            // the result type, if one follows on the same line: funct(i32) bool
            const TokenKind next = peek().kind;
            const bool starts_a_type = next == TokenKind::Identifier || next == TokenKind::Star ||
                                       next == TokenKind::LBracket || next == TokenKind::LParen ||
                                       next == TokenKind::Funct;
            if (starts_a_type && !peek().newline_before) {
                function->result = parse_type();
                if (!function->result) return nullptr;
            }
            return function;
        }

        // typeof(x), a word only here, so it's still free as a name elsewhere
        if (check(TokenKind::Identifier) && peek().text == "typeof" && peek(1).kind == TokenKind::LParen) {
            advance();
            advance();
            auto of = std::make_unique<ast::TypeofType>(at);
            of->expr = parse_expression();
            if (!of->expr) return nullptr;
            if (!expect(TokenKind::RParen, "')' after the value")) return nullptr;
            return of;
        }

        // i32, Point, Geometry::Vec2, Pair<A, B>
        if (check(TokenKind::Identifier)) {
            auto named = std::make_unique<ast::NamedType>(at);
            named->path.push_back(advance().text);

            while (match(TokenKind::ColonColon)) {
                const Token &part = peek();
                if (!expect(TokenKind::Identifier, "a name after '::'")) return nullptr;
                named->path.push_back(part.text);
            }

            // underline all of Geometry::Vec2, not just Geometry (a path is always on one line)
            const SourceLocation &last = previous().location;
            if (last.line == at.line) named->location.length = last.column + last.length - at.column;

            if (match(TokenKind::Lt)) {
                do {
                    auto arg = parse_type();
                    if (!arg) return nullptr;
                    named->generic_args.push_back(std::move(arg));
                } while (match(TokenKind::Comma));

                if (!expect_closing_angle()) return nullptr;
            }
            return named;
        }

        diags_.error("expected-type", std::format("Expected a type but found '{}' instead", peek().text), peek().location);
        return nullptr;
    }

    // The lexer reads >> as one token, but in Pair<i32, Pair<i32, f64>> it closes two
    // lists. The inner list uses the first half; the outer one consumes the token.
    bool Parser::expect_closing_angle() {
        if (match(TokenKind::Gt)) return true;

        if (check(TokenKind::GtGt)) {
            if (half_of_gtgt_used_) {
                half_of_gtgt_used_ = false;
                advance();
            } else {
                half_of_gtgt_used_ = true;
            }
            return true;
        }

        diags_.error("unexpected-token", std::format("Expected '>' but found '{}' instead", peek().text), peek().location);
        return false;
    }
} // namespace eliz

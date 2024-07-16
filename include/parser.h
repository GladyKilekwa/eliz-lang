#pragma once

#include "Token.h"
#include "Lexer.h"
#include "AST.h"

namespace eliz
{
    class Parser {
    private:
        TokenStream* _tok_stream;
        TokenStream::iterator _tok_iter;
        fs::path _file;

        auto advance() -> Token {
            return *_tok_iter++;
        }

        auto curr() -> Token {
            return *_tok_iter;
        }

        bool is_eof() {
            return curr().type_ == TokenType::EOFile;
        }

        Token eat(TokenType type) {
            debug("INSIDE THE eat() function: TokenType type: " + std::to_string((int)type));

            if (is_eof()) {
                debug("INSIDE THE first `if` of eat() function: TokenType Type");

                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    std::string("Expected a `" + bsc::toLower(TokenTypeStr.at(type)) + "` before the end of file"),
                    curr().pos
                )
                .log()
                .abort();
            }

            if (curr().type_ == type)
                return advance();

            else {
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    std::string("Unexpected token `" + (curr().type_ == TokenType::String ? "\"" + curr().value + "\"" : curr().value) + "` (" + bsc::toLower(TokenTypeStr.at(curr().type_)) + ") while expecting a `" + bsc::toLower(TokenTypeStr.at(type)) + "`"),
                    curr().pos
                )
                .log()
                .abort();
            }

            debug("END OF THE eat() function: TokenType Type");
        }

        Token eat(std::string Value, std::string Message, std::string HelpMsg = "") {
            debug("INSIDE THE eat() function: std::string Value, std::string Message; Pos: " + curr().pos.toString());

            if (curr().value == Value && !is_eof())
                return advance();

            else {
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    Message,
                    curr().pos,
                    HelpMsg
                )
                .log()
                .abort();
            }

            debug("END OF THE eat() function: std::string Value, std::string Message");
        }

    public:
        Parser(TokenStream* stream, fs::path filename)
            : _tok_stream(stream),
              _file(filename),
              _tok_iter(stream->begin())
        {}

        ast::Program* produce_ast() {
            debug("Program *produce_ast()");

            ast::Program* prog = new ast::Program;
            ast::Stmt* statement = nullptr;


            while (!is_eof()) {
                debug("inside the produce_ast() loop");

                statement = parse_stmt();

                if (statement) {
                    prog->body.push_back(statement);
                    eat_stmt_terminator(statement);

                    // Exception(
                    //     ExceptionType::SyntaxException,
                    //     ExceptionKind::Error,
                    //     "<test>: "+std::to_string(int(statement->tag)),
                    //     statement->loc
                    // ).log();
                }
            }

            prog->setLoc(Loc { _file, 1, 1, curr().pos.line_end, curr().pos.col_end });

            debug("after Program *produceAST()");
            return prog;
        }

        void eat_stmt_terminator(ast::Stmt* statement) {
            // Eat the `;` if there is one
            if (std::find(
                    TerminatorLessStatements.begin(),
                    TerminatorLessStatements.end(),
                    statement->tag
                ) == TerminatorLessStatements.end()) {
                if (curr().name == StatementTerminator && curr().type_ != EOFile)
                    advance();

                //! Now optional semi-colon
                // else
                // {
                //     Exception(ExceptionType::SyntaxException, false, "Expected a ';' before '" + _tok_iter->value + "', right after '" + previous().value + "'", previous().pos.file, previous().pos.line, previous().pos.end, previous().pos.end + 1, ";").log();
                //     exit(EXIT_FAILURE);
                // }
            }
        }

        ast::Stmt* parse_stmt() {
            debug("BEGINNING END OF parse_stmt()");

            ast::Stmt* res = nullptr;

            if (curr().name == "VAR" || curr().name == "CONST")
                res = parse_var_decl();

            else if (curr().name == "FUNCT")
                res = parse_func_def();

            else if (curr().name == "RETURN")
                res = parse_return_stmt();

            else if (curr().name == "IF")
                res = parse_if_stmt();

            else if (curr().name == "STRUCT")
                res = parse_struct_decl();

            else if (curr().name == "WHILE")
                res = parse_while_stmt();

            // else if (curr().name == "ALIAS")
            //     res = parse_alias_stmt();

            else if (curr().name == "IMPORT")
                res = parse_import_stmt();

            // else if (curr().name == "NAMESPACE")
            //     res = parse_namespace();

            else if (curr().name == "CONTINUE")
                res = parse_continue_stmt();

            else if (curr().name == "BREAK")
                res = parse_break_stmt();

            // else if (curr().name == "MODULE")
            //     res = parse_module_decl();

            else if (curr().name == "DEFER")
                res = parse_defer_stmt();

            else if (curr().name == "L_CBRA")
                res = parse_block_stmt();

            else
                res = parse_expr();

            debug("END OF parse_stmt()");
            return res;
        }

        ast::Stmt* parse_defer_stmt() {
            Loc pos = eat(TokenType::Keyword).pos;
            auto res = new ast::DeferStmt(parse_stmt());

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;
            res->setLoc(pos);
            return res;
        }

        // ast::Stmt* parse_module_decl();

        ast::Stmt* parse_break_stmt() {
            return new ast::BreakStmt(eat(TokenType::Keyword).pos);
        }

        ast::Stmt* parse_continue_stmt() {
            return new ast::ContinueStmt(eat(TokenType::Keyword).pos);
        }

        std::vector<ast::Stmt*> parse_block() {
            std::vector<ast::Stmt*> res;

            if (curr().name == "L_CBRA") {
                advance();

                while (curr().name != "R_CBRA" && curr().type_ != EOFile) {
                    res.push_back(parse_stmt());
                    eat_stmt_terminator(res.back());
                }

                eat("}", "Expected a `}` after the block");
            }
            else {
                eat(":", "Expected a `{` or `:` before the block");
                auto s = parse_stmt();
                res.push_back(s);
                eat_stmt_terminator(s);
            }

            return res;
        }

        ast::Stmt* parse_block_stmt() {
            Loc pos = curr().pos;
            auto res = new ast::BlockStmt(parse_block());

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;
            res->setLoc(pos);
            return res;
        }

        ast::Stmt* parse_import_stmt() {
            auto pos = eat(TokenType::Keyword).pos;
            ast::ImportStmt* res = new ast::ImportStmt(eat(TokenType::String).value);

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;
            res->setLoc(pos);
            return res;
        }

        // ast::Stmt *parse_alias_stmt()
        // {
        //     eat(TokenType::Keyword);
        //     std::string id = eat(TokenType::Identifier).value;
        //     ast::Type *ty = parse_type();
        //     return new AliasStmt(id, ty);
        // }

        ast::Stmt* parse_while_stmt() {
            Loc pos = eat(TokenType::Keyword).pos;
            ast::WhileStmt* res = new ast::WhileStmt;
            res->condition = parse_expr();
            res->body = parse_stmt();

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;

            eat_stmt_terminator(res->body);

            res->setLoc(pos);
            return res;
        }

        ast::Stmt* parse_struct_decl() {
            Loc pos = eat(TokenType::Keyword).pos;
            auto id = eat(TokenType::Identifier);
            ast::StructDeclStmt* res = new ast::StructDeclStmt(id.value);
            std::pair<std::string, ast::Type*> currTy;

            if (res->name.size() < 2) {
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Warning,
                    "Structure identifier too short",
                    id.pos
                ).log();
            }
            if (curr().value == "<") {
                eat(TokenType::Operator);

                do {
                    res->generic_params.push_back(eat(TokenType::Identifier).value);
                    if (curr().value != ">")
                        eat(",", "Expected a ',' or '>' after the generic type identifier");
                } while (curr().value != ">");
                eat(">", "Expected a '>' after generic parameters");
            }

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;

            if (curr().name == StatementTerminator) {
                res->setLoc(pos);
                res->is_opaque = true;
                return res;
            }

            eat("{", "Expected `{` before structure `" + id.value + "` definition", "{");

            while (curr().name != "R_CBRA" && curr().type_ != EOFile) {
                currTy.first = eat(TokenType::Identifier).value;
                eat("@", "Need a type for the structure member");
                currTy.second = parse_type();
                res->fields.push_back(currTy);

                while (curr().value == ",") {
                    eat(TokenType::Symbol);
                    currTy.first = eat(TokenType::Identifier).value;
                    eat("@", "Need a type for the structure member");
                    currTy.second = parse_type();
                    res->fields.push_back(currTy);
                }
            }
            eat("}", "Expected '}' after structure declaration");
            res->is_opaque = false;
            
            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;

            res->setLoc(pos);

            return res;
        }

        ast::Stmt* parse_if_stmt() {
            eat(TokenType::Keyword);

            ast::Expr* condition = parse_expr();
            ast::Stmt* body = parse_stmt();
            ast::Stmt* elseBody = nullptr;

            eat_stmt_terminator(body);

            if (curr().name == "ELSE") {
                eat(TokenType::Keyword);
                elseBody = parse_stmt();
                eat_stmt_terminator(elseBody);
            }

            return new ast::IfStmt(condition, body, elseBody);
        }

        ast::Stmt* parse_return_stmt() {
            auto pos = eat(TokenType::Keyword).pos;
            auto res = new ast::ReturnStmt;

            if (curr().name != StatementTerminator)
                res->value = parse_expr();

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;
            res->setLoc(pos);

            return res;
        }

        ast::Stmt* parse_func_decl() {
            Loc pos = eat(TokenType::Keyword).pos;
            ast::FuncDeclStmt* res = new ast::FuncDeclStmt;

            if (curr().name == "TYPE_SPEC") {
                advance();
                res->return_type = parse_type();
            }

            res->name = parse_identifier_expr();

            if (curr().name != StatementTerminator) {
                eat("(", "Expected a `(` or `;`");

                if (curr().name != "R_PAR") {
                    do {
                        ast::IdentifierExpr* param_name = nullptr;
                        ast::Type* param_ty = nullptr;

                        param_name = parse_identifier_expr();
                        
                        if (curr().name == "TYPE_SPEC") {
                            advance();
                            param_ty = parse_type();
                        }

                        res->parameters.insert({ param_name, param_ty });
                        if (curr().name != "COMMA")
                            break;

                    } while (advance().name == "COMMA");
                }
                eat(")", "Expected a `)`");

                pos.line_end = previous().pos.line_end;
                pos.col_end = previous().pos.col_end;
            }

            res->setLoc(pos);

            return res;
        }

        ast::Stmt* parse_func_def() {
            ast::FuncDefStmt* res = new ast::FuncDefStmt(bsc::getDerivedFromBase<ast::Stmt, ast::FuncDeclStmt>(parse_func_decl()));

            if (curr().name == StatementTerminator)
                return res->proto;

            else if (curr().name == "EQ") {
                advance();
                ast::Expr* e = parse_expr();
                res->body.push_back(
                    new ast::ReturnStmt(e)
                );

                if (curr().name != StatementTerminator)
                    Exception(
                        ExceptionType::SyntaxException,
                        ExceptionKind::Error,
                        "Expected a `;` after the inline function",
                        curr().pos,
                        ";"
                    )
                    .log()
                    .abort();

                advance();
            }
            else
                res->body = parse_block();

            res->loc.line_start = res->proto->loc.line_start;
            res->loc.col_start = res->proto->loc.col_start;
            res->loc.line_end = previous().pos.line_end;
            res->loc.col_end = previous().pos.col_end;

            return res;
        }

        ast::Stmt* parse_var_decl() {
            Loc pos = curr().pos;
            const bool is_constant = eat(TokenType::Keyword).name == "CONST";
            ast::Type *var_type = nullptr;

            // if (global_flag && curr().name != "TYPE_SPEC")
            // {
            //     throw_syntax_err("Global variables need to be typed");
            // }

            if (curr().name == "TYPE_SPEC") {
                eat(TokenType::Symbol);
                var_type = parse_type();
            }

            // pos.end = curr().pos.end;
            std::string identifier = eat(TokenType::Identifier).value;
            if (curr().name == eliz::StatementTerminator)
            {
                if (is_constant)
                    Exception(
                        ExceptionType::SyntaxException,
                        ExceptionKind::Error,
                        "Expected a value for the constant variable",
                        curr().pos
                    )
                    .log()
                    .abort();

                return new ast::VarDeclStmt(is_constant, false, var_type, identifier, nullptr);
            }
            eat("=", "Expected '=' or ';' after the variable identifier", "=");
            return new ast::VarDeclStmt(
                is_constant, false, var_type, identifier, parse_expr()
            );
        }

        ast::Expr* parse_expr() {
            return parse_assign_expr();
        }

        ast::Expr* parse_assign_expr() {
            Loc pos = curr().pos;
            ast::Expr* left = parse_logicalOR_expr();

            if (
                curr().name == "EQ" ||
                curr().name == "PL_EQ" ||
                curr().name == "MI_EQ" ||
                curr().name == "TI_EQ" ||
                curr().name == "DI_EQ"
            ) {
                Token op = eat(TokenType::Operator);
                ast::Expr* value = parse_assign_expr();
                // pos.end = previous().pos.end;
                return new ast::AssignExpr(left, op, value);
            }

            return left;
        }

        ast::Expr* parse_logicalOR_expr() {
            ast::Expr* left = parse_logicalAND_expr();

            while (curr().name == "OR") {
                Token op = advance();
                ast::Expr* right = parse_logicalAND_expr();
                left = new ast::BinaryExpr(
                    left, op, right
                );
            }

            return left;
        }

        ast::Expr* parse_logicalAND_expr() {
            ast::Expr* left = parse_equality_expr();

            while (curr().name == "AND") {
                Token op = advance();
                ast::Expr* right = parse_equality_expr();
                left = new ast::BinaryExpr(
                    left, op, right
                );
            }

            return left;
        }

        ast::Expr* parse_equality_expr() {
            ast::Expr* left = parse_comparison_expr();

            while (curr().name == "EQ_EQ" || curr().name == "NOT_EQ") {
                Token op = advance();
                ast::Expr* right = parse_comparison_expr();
                left = new ast::BinaryExpr(
                    left, op, right
                );
            }

            return left;
        }

        ast::Expr* parse_comparison_expr() {
            ast::Expr* left = parse_bitwise_shift_expr();

            while (
                curr().value == ">=" ||
                curr().value == "<=" ||
                curr().value == ">" ||
                curr().value == "<"
            ) {
                Token op = advance();
                ast::Expr* right = parse_bitwise_shift_expr();
                left = new ast::BinaryExpr(
                    left, op, right
                );
            }

            return left;
        }

        Token merge(std::vector<Token> tks) {

            if (tks.empty())
            {
                tks.push_back(curr());
                tks.push_back(next());
            }

            // DEBUG << "Token merge: [" << tks.size() << "]\n";

            std::string tval;
            for (Token t : tks)
            {
                tval.append(t.value);
            }

            // DEBUG << "Token merge: " << tval << "\n";

            // if (is_valid_token(tval)) {
            Loc pos = tks.front().pos;
            // pos.end = tks.back().pos.end;
            TokenType type = getTokenType(tval) == TokenType::Undefined ? tks.front().type_ : getTokenType(tval);
            std::string name = getTokenName(tval);

            // DEBUG << "Token found: " << (int)type << " | " << name << "\n";

            return Token (
                type,
                tval,
                name,
                pos
            );
            // } else {
            //     DEBUG << "Token not found!\n";
            //     return tks.front();
            // }
        }

        ast::Expr* parse_bitwise_shift_expr() {
            ast::Expr* left = parse_additive_expr();

            // if (/*Right Shift*/ curr().value == ">" && next().value == ">")

            while (curr().name == "BW_LSHIFT" || merge({}).value == ">>")
            {
                Token op;

                if (curr().name == "BW_LSHIFT")
                    op = advance();
                else
                {
                    op = merge({});
                    op.name = "BW_RSHIFT";
                    advance();
                    advance();
                }

                ast::Expr* right = parse_additive_expr();
                left = new ast::BinaryExpr(left, op, right);
            }

            return left;
        }

        ast::Expr* parse_additive_expr() {
            ast::Expr* left = parse_multiplicative_expr();

            while (curr().value == "+" || curr().value == "-")
            {
                Token op = advance();
                ast::Expr* right = parse_multiplicative_expr();
                left = new ast::BinaryExpr(
                    left, op, right
                );
            }

            return left;
        }

        ast::Expr* parse_multiplicative_expr() {
            ast::Expr* left = parse_sizeof_expr();

            while (curr().name == "MUL" || curr().name == "DIV" || curr().name == "MOD")
            {
                Token op = advance();
                ast::Expr* right = parse_sizeof_expr();
                // Division by zero checking at parsing
                if ((op.name == "DIV" || op.name == "MOD") && right->tag == ast::Stmt::NUMERIC_LITERAL_EXPR) {
                    if (bsc::getDerivedFromBase<ast::Stmt, ast::NumericLiteralExpr>(right)->value == 0.0) {
                        Exception(
                            ExceptionType::SyntaxException,
                            ExceptionKind::Error,
                            "Attempt to divide by zero",
                            right->loc
                        )
                        .log()
                        .abort();
                    }
                }
                left = new ast::BinaryExpr(left, op, right);
            }

            return left;
        }

        ast::Expr* parse_sizeof_expr() {
            if (curr().name == "SIZEOF") {
                Loc pos = eat(TokenType::Keyword).pos;
                ast::Type* val = parse_type();

                pos.col_end = val->loc.col_end;
                pos.line_end = val->loc.line_end;

                return new ast::SizeofExpr(val, pos);
            }

            return parse_unary_expr();
        }

        bool not_str(Token t) {
            return t.type_ != TokenType::String && t.type_ != TokenType::Char;
        }

        ast::Expr* parse_unary_expr() {
            Loc pos = curr().pos;
            if (curr().name == "MINUS" || curr().name == "BANG" || curr().value == "BW_AND" || curr().name == "MUL") {
                Token op = advance();
                ast::Expr* right = parse_unary_expr();

                pos.col_end = right->loc.col_end;
                pos.line_end = right->loc.line_end;


                right = new ast::UnaryExpr(right, op);
                right->setLoc(pos);
                return right;
                // throw_syntax_err("Expected a '-' or '!' for unary expression");
            }

            return parse_subscript_expr();
        }

        ast::Expr* parse_subscript_expr() {
            // debug("ast::Expr* parse_subscript_expr()");
            ast::Expr* left = parse_call_member_expr();
            while (curr().name == "L_SBRA") {
                advance();
                Loc pos = left->loc;
                ast::Expr* idx = parse_expr();
                eat("]", "Expected a ']' after subscript expression");
                pos.line_end = previous().pos.line_end;
                pos.col_end = previous().pos.col_end;
                left = new ast::SubscriptExpr(left, idx);
                left->setLoc(pos);
            }
            return left;
        }

        ast::Expr* parse_call_member_expr() {
            // debug("ast::Expr* parse_call_member_expr()");
            ast::Expr* member = parse_member_expr();
            std::vector<ast::Type *> generics;

            if (member->tag != ast::Stmt::MEMBER_EXPR && member->tag != ast::Stmt::SCOPE_ACCESS_EXPR && member->tag != ast::Stmt::IDENTIFIER_EXPR && member->tag != ast::Stmt::STRING_LITERAL_EXPR)
                return member;

            // I want this to be possible:
            // builder.build().unwrap()

            // Generic type parameters parsing
            if (not_str(curr()) && curr().value == "!" && next().value == "<")
            {
                eat(TokenType::Symbol);
                eat(TokenType::Operator);
                do
                {
                    generics.push_back(parse_type());
                    if (curr().value != ">")
                        eat(",", "Expected a ',' or '>' after the generic parameter");
                } while (curr().value != ">");
                eat(">", "Expected a '>' after generic parameters");
            }

            while (curr().value == "(" && not_str(curr())) {
                member = parse_call_expr(member, generics);
            }

            return member;
        }

        ast::Expr* parse_call_expr(ast::Expr* caller, std::vector<ast::Type*> generics = {}) {
            // debug("ast::Expr* parse_call_expr(ast::Expr* caller)");
            ast::Expr* call_exp = new ast::CallExpr(
                caller,
                generics,
                parse_args()
            );

            Loc pos = caller->loc;

            // We get the last position because the parse_args() function
            // already ate the '(...)' after the caller

            pos.col_end = previous().pos.col_end;
            pos.line_end = previous().pos.line_end;

            call_exp->setLoc(pos);
            return call_exp;
        }

        ast::Expr* parse_scope_res() {
            // debug("ast::Expr* parse_scope_res()");
            ast::Expr* left = parse_primary_expr();
            Loc pos = left->loc;

            while (curr().name == "SCOPE") {
                eat(TokenType::Operator);
                auto right = parse_primary_expr();
                left = new ast::ScopeAccessExpr(left, right);
                pos.col_end = right->loc.col_end;
                pos.line_end = right->loc.line_end;
                left->setLoc(pos);
            }

            return left;
        }

        const std::string match_closing_pair(std::string left) const {
            if (left == "{")
                return "}";
            else if (left == "(")
                return ")";
            else if (left == "[")
                return "]";
            else if (left == "<")
                return ">";
                
            return "<unknown-opening>";
        }

        Token previous() {
            return (_tok_iter - 1 != _tok_stream->end() ? *(_tok_iter - 1) : curr());
        }

        Token next() {
            return (_tok_iter + 1 != _tok_stream->end() ? *(_tok_iter + 1) : curr());
        }

        ast::Expr* parse_member_expr() {
            // debug("ast::Expr* parse_member_expr()");
            ast::Expr* object = parse_scope_res();
            Loc pos = object->loc;

            while (curr().name == "DOT") {
                eat(TokenType::Symbol);
                ast::Expr* prop;

                prop = parse_primary_expr();
                if (prop->tag != ast::Stmt::IDENTIFIER_EXPR)
                {
                    Exception(
                        ExceptionType::SyntaxException,
                        ExceptionKind::Error,
                        "The member to access must always be an identifier"
                    )
                    .log()
                    .abort();
                }

                pos.col_end = prop->loc.col_end;
                pos.line_end = prop->loc.line_end;

                object = new ast::MemberExpr(
                    object,
                    prop
                );

                object->setLoc(pos);
            }

            return object;
        }

        ast::IdentifierExpr* parse_identifier_expr()
        {
            debug("[TokenType::Identifier] ast::Expr* parse_primary_expr()");
            Token ident = eat(TokenType::Identifier);
            auto id = new ast::IdentifierExpr(ident.value);
            id->setLoc(ident.pos);

            if (id->symbol.size() >= 45)
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Warning,
                    "The identifier is too long",
                    ident.pos
                ).log();

            return id;
        }

        ast::Expr* parse_numeric_expr() {
            debug("[TokenType::Numeric] ast::Expr* parse_primary_expr()");

            Token number = eat(TokenType::Numeric);
            std::string num = number.value;

            try {
                if (std::count(num.begin(), num.end(), '.') >= 1)
                    return new ast::NumericLiteralExpr(
                        std::stod(num),
                        true
                    );

                uint64_t val = 0;
                if (num.size() >= 3 && num.at(0) == '0')
                {
                    if (num.at(1) == 'x')
                        val = std::stoul(num, nullptr, 16);

                    else if (num.at(1) == 'b')
                        val = std::stoul(bsc::split(num, 'b')[1], nullptr, 2);

                    else if (num.at(1) == 'o')
                        val = std::stoul(bsc::split(num, 'o')[1], nullptr, 8);

                    else if (num.at(1) == 'd')
                        val = std::stoul(bsc::split(num, 'd')[1], nullptr, 10);
                }
                else
                    val = std::stoul(num);

                return new ast::NumericLiteralExpr(
                    (double)val,
                    false,
                    number.pos
                );
            }
            catch (std::out_of_range &e) {
                Exception(ExceptionType::SyntaxException, ExceptionKind::Error, "Number too large to handle", number.pos).log();
                exit(EXIT_FAILURE);
            }
        }

        ast::Expr* parse_primary_expr() {
            // debug("ast::Expr* parse_primary_expr()");
            TokenType tk = curr().type_;
            Loc pos = curr().pos;

            if (tk == TokenType::Identifier)
                return parse_identifier_expr();

            else if (tk == TokenType::Numeric)
                return parse_numeric_expr();

            else if (tk == TokenType::String) {
                debug("[TokenType::String] ast::Expr* parse_primary_expr()");
                return
                    new ast::StringLiteralExpr(
                        encode_str(eat(TokenType::String).value),
                        pos
                    );
            }
            else if (tk == TokenType::Keyword && (curr().name == "TRUE" || curr().name == "FALSE"))
            {
                debug("[BOOLEAN] ast::Expr* parse_primary_expr()");
                return new ast::BoolLiteralExpr(
                    eat(TokenType::Keyword).name == "TRUE",
                    pos
                );
            }
            else if (tk == TokenType::Symbol && curr().name == "L_PAR") {
                debug("[PAREN] ast::Expr* parse_primary_expr()");
                eat(TokenType::Symbol);
                ast::Expr* val = parse_expr();
                eat(")", "Unexpected token found inside parentheses");
                return val;
            }
            else if (tk == TokenType::Symbol && curr().name == "L_CBRA")
            {
                debug("[INIT LIST] ast::Expr* parse_primary_expr()");

                eat(TokenType::Symbol);
                ast::InitListExpr* res = new ast::InitListExpr;
                res->setLoc(curr().pos);

                while (curr().name != "R_CBRA" && curr().type_ != EOFile) {
                    res->values.push_back(parse_expr());

                    while (curr().name == "COMMA") {
                        eat(TokenType::Symbol);
                        res->values.push_back(parse_expr());
                    }
                }

                eat("}", "Expected a '}' after the initializer list");
                return res;
            }
            
            // else if (tk == TokenType::Symbol && curr().value == "@")
            //     return parse_struct_literal();

            else if (tk == TokenType::Keyword && curr().name == "NULL")
                return new ast::NullExpr(advance().pos);

            else if (tk == TokenType::Keyword && curr().name == "IF")
                return parse_if_expr();

            else if (tk == TokenType::Char)
                return new ast::CharExpr(
                    encode_str(eat(TokenType::Char).value).front()
                );

            // TODO built-ins expressions (BIE)
            // else if (curr().name == "HASH") {

            // }

            else {
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    "Unexpected token `" + curr().value + "` (" + bsc::toLower(TokenTypeStr.at(curr().type_)) + ")",
                    curr().pos
                )
                .log()
                .abort();
            }
        }

        ast::Expr* parse_if_expr() {
            Loc pos = eat(TokenType::Keyword).pos;
            ast::Expr* cond = parse_expr();
            ast::Expr* then_value = parse_expr();
            if (curr().type_ != TokenType::Keyword && curr().value != "else")
            {
                Exception(
                    ExceptionType::SyntaxException, 
                    ExceptionKind::Error, 
                    "Expected a 'else' after the if value",
                    curr().pos
                ).log();

                exit(EXIT_FAILURE);
            }
            eat(TokenType::Keyword);
            ast::Expr* else_value = parse_expr();
            // pos.end = else_value->position.end;
            return new ast::IfExpr(cond, then_value, else_value);
        }

        // ast::Expr* parse_struct_literal() {
            // debug("ast::Expr* parse_struct_literal()");
        //     auto pos = eat(TokenType::Symbol).pos;
        //     std::map<std::string, ast::Expr* > res_map;
        //     ast::Type *str_type = parse_type();
        //     // pos.end = previous().pos.end;
        //     bool isunnamed = false;
        //     Token opening_token;

        //     if (curr().name == "L_PAR" || curr().name == "L_CBRA")
        //         opening_token = eat(TokenType::Symbol);

        //     else
        //         throw_syntax_err("Expected a '{' or a '(' after the structure literal type");

        //     debug("[LOOP] ast::Expr* parse_struct_literal()");
        //     uint64_t counter = 0;

        //     if (opening_token.name == "L_PAR")
        //         isunnamed = true;

        //     while (curr().name != getTokenName(match_closing_pair(opening_token.value)) && curr().type_ != EOFile)
        //     {
        //         std::pair<std::string, ast::Expr*> field;
        //         field.first = std::to_string(counter);
        //         if (!isunnamed)
        //         {
        //             field.first = eat(TokenType::Identifier).value;
        //             eat(":", "Expected a ':' after struct field name, in struct literal");
        //         }
        //         field.second = parse_expr();
        //         res_map.insert(res_map.end(), field);
        //         debug("Field of struct literal counter: " + std::to_string(counter) + "\n");
        //         if (curr().value != match_closing_pair(opening_token.value))
        //         {
        //             eat(",", "Expected a ',' or a '" + match_closing_pair(opening_token.value) + "' after the field value, in the structure literal");
        //         }

        //         counter++;
        //     }
        //     eat(match_closing_pair(opening_token.value), "Expected a '" + match_closing_pair(opening_token.value) + "' after the structure literal");
        //     debug("\n[END] COUNTER: " + std::to_string(counter + 1) + " ast::Expr* parse_struct_literal()\n");

        //     bool is_const = true;

        //     for (auto &p : res_map)
        //     {
        //         if (p.second->tag != ast::Stmt::NUMERIC_LITERAL_EXPR)
        //             is_const = false;
        //     }

        //     return new ast::StructLiteralExpr(str_type, res_map, isunnamed, false, is_const, pos);
        // }

        std::vector<ast::Expr*> parse_args() {
            eat("(", "Expected a '('");
            std::vector<ast::Expr*> args;

            if (curr().value != ")")
                parse_args_list();

            eat(")", "Expected a `)`", ")");
            return args;
        }

        std::vector<ast::Expr*> parse_args_list() {
            std::vector<ast::Expr*> args;
            args.push_back(parse_expr());

            while (curr().name == "COMMA") {
                eat(TokenType::Symbol);
                args.push_back(parse_expr());
            }

            return args;
        }

        ast::Type* parse_type() {
            debug("[BEGIN] ast::Type *parse_type()");
            Loc pos = curr().pos;
            if (curr().name == "L_SBRA") {
                eat(TokenType::Symbol);
                uint32_t arrSize = 0;
                ast::Type* elType = nullptr;
                if (curr().value != "]") {
                    auto tmp = eat(TokenType::Numeric);

                    if (std::count(tmp.value.begin(), tmp.value.end(), '.') >= 1)
                        Exception(
                            ExceptionType::SyntaxException,
                            ExceptionKind::Error,
                            "Use of a floating point value while expecting a constant",
                            tmp.pos
                        )
                        .log()
                        .abort();

                    if (std::stoi(tmp.value) == 0) {
                        Exception(
                            ExceptionType::SyntaxException,
                            ExceptionKind::Error,
                            "Array types must be sized or unsized, not zero-sized",
                            tmp.pos
                        )
                        .log()
                        .abort();
                    }

                    arrSize = std::stoi(tmp.value);
                }
                eat("]", "Expected a ']' or a size for the array type");

                elType = parse_type();
                if (!elType) {
                    Exception(
                        ExceptionType::SyntaxException,
                        ExceptionKind::Error,
                        "Expected a type for the array"
                    )
                    .log()
                    .abort();
                }

                pos.col_end = elType->loc.col_end;
                pos.line_end = elType->loc.line_end;

                auto res = new ast::ArrayType(elType, arrSize);
                res->setLoc(pos);
                return res;
            }
            else if (curr().name == "MUL") {
                eat(TokenType::Operator);
                ast::Type* pointedTo = parse_type();
                // // pos.end = pointedTo->position.end;
                auto res = new ast::PointerType(pointedTo);
                res->setLoc(pos);
                return res;
            }
            else if (curr().name == "L_PAR") {
                eat(TokenType::Symbol);
                std::vector<ast::Type *> tys;

                do {
                    tys.push_back(parse_type());
                    if (curr().name != "R_PAR") {
                        eat(",", "Expected a ',' as type separator, in tuple type");
                    }
                } while (curr().name != "R_PAR" && curr().type_ != EOFile);
                eat(")", "Expected a `)` to close the tuple type");

                pos.line_end = previous().pos.line_end;
                pos.col_end = previous().pos.col_end;
                
                auto res = new ast::TupleType(tys);
                res->setLoc(pos);
                return res;
            }
            else if (curr().type_ == TokenType::Identifier) {
                ast::BaseType* base = new ast::BaseType(eat(TokenType::Identifier).value);
                base->setLoc(pos);
                // Base Type parsing
                if (curr().value != "<")
                    return base;

                // Generic Type parsing
                // e.g: vector<i32>
                std::vector<ast::Type*> generic_params;

                eat("<", "Expected a `<` before the generic parameters");

                do {
                    generic_params.push_back(parse_type());
                    if (curr().value != ">")
                        eat(",", "Expected a `,` or `>` after the generic parameter");
                } while (curr().value != ">");

                advance();
                pos.line_end = previous().pos.line_end;
                pos.col_end = previous().pos.col_end;

                auto res = new ast::GenericType(base, generic_params);
                res->setLoc(pos);
                return res;
            }
            else {
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    "Unexpected token `" + curr().value + "` while expecting a type",
                    curr().pos
                )
                .log()
                .abort();
            }
        }

        std::string encode_str(std::string s) {
            std::string res;

            for (std::string::iterator it = s.begin(); it != s.end();) {
                auto c = *it;
                it++;
                if (c == '\\' && it != s.end()) {
                    switch (*it)
                    {
                    case '"': /* Backslash */
                        c = '"';
                        break;
                    case 'n': /* Line feed/New line */
                        c = '\n';
                        break;
                    case 't': /* Horizontal tab */
                        c = '\t';
                        break;
                    case 'a': /* Audible bell */
                        c = '\a';
                        break;
                    case 'b': /* Backspace */
                        c = '\b';
                        break;
                    case 'f': /* Form feed/New page */
                        c = '\f';
                        break;
                    case 'r': /* Carriage return */
                        c = '\r';
                        break;
                    case 'v': /* Vertical tab */
                        c = '\v';
                        break;
                    case '\\':
                        c = '\\';
                        break;

                    case '\'':
                        c = '\'';
                        break;

                    default:
                    {
                        auto prev = previous();
                        // auto tmp = prev.pos.start + std::distance(s.begin(), it);
                        Exception(
                            ExceptionType::SyntaxException,
                            ExceptionKind::Warning,
                            "Unknown escape sequence: '\\" + std::string(1, *it) + "'",
                            prev.pos
                        ).log();
                    }
                        continue;
                    }
                    it++;
                }
                res += c;
            }

            return res;
        }
    };
}
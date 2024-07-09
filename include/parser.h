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

        auto advance() -> std::optional<Token> {
            if (_tok_iter + 1 == _tok_stream->end())
                return std::nullopt;

            return *_tok_iter++;
        }

        auto curr() -> Token {
            return *_tok_iter;
        }

        Token eat(TokenType type) {
            debug("INSIDE THE eat() function: TokenType type: " + std::to_string((int)type));

            if (is_eof()) {
                debug("INSIDE THE first `if` of eat() function: TokenType Type");

                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    std::string("Expected a `" + TokenTypeStr.at(type) + "` before the end of file"),
                    curr().pos
                ).log();
                
                exit(EXIT_FAILURE);
            }

            if (curr().type_ == type)
                return advance().value();

            else {
                Exception(
                    ExceptionType::SyntaxException,
                    ExceptionKind::Error,
                    std::string("Unexpected token `" + (curr().type_ == TokenType::String ? "\"" + curr().value + "\"" : curr().value) + "` (" + bsc::toLower(TokenTypeStr.at(curr().type_)) + ") while expecting a `" + bsc::toLower(TokenTypeStr.at(type)) + "`"),
                    curr().pos
                ).log();
                
                exit(EXIT_FAILURE);
            }

            debug("END OF THE eat() function: TokenType Type");
        }

        Token eat(std::string Value, std::string Message, std::optional<std::string> HelpMsg = std::nullopt) {
            debug("INSIDE THE eat() function: std::string Value, std::string Message; Pos: " + curr().pos.toString());

            if (curr().value == Value && curr().type_ != EOFile)
                return advance().value();

            else
            {
                Exception(ExceptionType::SyntaxException, ExceptionKind::Error, std::string(Message), curr().pos, HelpMsg).log();
                exit(EXIT_FAILURE);
            }
            debug("END OF THE eat() function: std::string Value, std::string Message");
        }

        bool is_eof() {
            return _tok_iter->type_ == TokenType::EOFile;
        }

    public:
        Parser() {}

    public:
        ast::Program* produce_ast() {
            debug("Program *produceAST()");

            ast::Program* prog = new ast::Program;
            ast::Stmt* statement = nullptr;

            prog->setLoc(Loc(_file, 0, 0));

            while (!is_eof()) {
                debug("inside the produceAST() loop");

                statement = parse_stmt();

                if (statement != nullptr)
                    prog->body.push_back(statement);
            }

            
            debug("after Program *produceAST()");
            return prog;
        }

        ast::ast::Stmt *parse_stmt() {
            debug("BEGINNING END OF parse_stmt()");

            ast::ast::Stmt* res;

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

            else if (curr().name == "ALIAS")
                res = parse_alias_stmt();

            else if (curr().name == "IMPORT")
                res = parse_import_stmt();

            // else if (curr().name == "NAMESPACE")
            //     res = parse_namespace();

            else if (curr().name == "CONTINUE")
                res = parse_continue_stmt();

            else if (curr().name == "BREAK")
                res = parse_break_stmt();

            else if (curr().name == "MODULE")
                res = parse_module_decl();

            else if (curr().name == "DEFER")
                res = parse_defer_stmt();

            else if (curr().name == "L_CBRA")
                res = parse_block_stmt();

            else
                res = parse_expr();

            std::vector<ast::Stmt::NodeKind> doesNotExpectSemi{
                ast::Stmt::FUNC_DEF_STMT,
                ast::Stmt::IF_STMT,
                ast::Stmt::BLOCK_STMT,
                ast::Stmt::WHILE_STMT,
                ast::Stmt::STRUCT_DECL_STMT,
                ast::Stmt::DEFER_STMT};

            if (std::find(doesNotExpectSemi.begin(), doesNotExpectSemi.end(), res->tag) == doesNotExpectSemi.end())
            {
                if (curr().value == ElizTokens[eliz::StatementTerminator].second /* The semi-colon (;) */ && curr().type_ != EOFile)
                    advance();

                //! Now optional semi-colon
                // else
                // {
                //     Exception(ExceptionType::SyntaxException, false, "Expected a ';' before '" + _tok_iter->value + "', right after '" + previous().value + "'", previous().pos.file, previous().pos.line, previous().pos.end, previous().pos.end + 1, ";").log();
                //     exit(EXIT_FAILURE);
                // }
            }

            debug("END OF parse_stmt()");
            return res;
        }

        ast::Stmt* parse_defer_stmt()
        {
            Loc pos = eat(TokenType::Keyword).pos;
            ast::Stmt *body = parse_stmt();
            // pos.end = body->position.end;
            return (new ast::DeferStmt(body))->setLoc(pos);
        }

        ast::Stmt* parse_module_decl();

        ast::Stmt* parse_break_stmt() {
            return new ast::BreakStmt(eat(TokenType::Keyword).pos);
        }

        ast::Stmt *parse_continue_stmt() {
            return new ast::ContinueStmt(eat(TokenType::Keyword).pos);
        }

        std::vector<ast::Stmt *> parse_block()
        {
            std::vector<ast::Stmt *> res;
            if (curr().name == "L_CBRA")
            {
                eat(TokenType::Symbol);
                while (curr().name != "R_CBRA" && curr().type_ != EOFile)
                {
                    res.push_back(parse_stmt());
                }
                eat("}", "Expected a '}' after the block");
            }
            else
            {
                eat(":", "Expected a '{' or ':' before the block");
                res.push_back(parse_stmt());
            }
            return res;
        }

        ast::Stmt *parse_block_stmt()
        {
            Loc pos = curr().pos;
            auto res = new ast::BlockStmt(parse_block());
            res->setLoc(pos);
            return res;
        }

        ast::Stmt *parse_import_stmt()
        {
            auto pos = eat(TokenType::Keyword).pos;
            ast::ImportStmt *res = new ast::ImportStmt(eat(TokenType::String).value);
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

        ast::Stmt *parse_while_stmt()
        {
            eat(TokenType::Keyword);
            ast::Expr* condition = parse_expr();
            ast::Stmt* body = parse_stmt();

            return new ast::WhileStmt(condition, body);
        }

        ast::Stmt *parse_struct_decl()
        {
            Loc pos = eat(TokenType::Keyword).pos;
            auto id = eat(TokenType::Identifier);
            ast::StructDeclStmt *res = new ast::StructDeclStmt(id.value);
            if (res->name.size() < 2)
            {
                Exception(ExceptionType::SyntaxException, ExceptionKind::Warning, "Structure identifier too short", id.pos.file, id.pos.line, id.pos.start, id.pos.end).log();
            }
            std::pair<std::string, ast::Type *> currTy;
            if (curr().value == "<")
            {
                eat(TokenType::Operator);
                do
                {
                    res->generic_params.push_back(eat(TokenType::Identifier).value);
                    if (curr().value != ">")
                        eat(",", "Expected a ',' or '>' after the generic type identifier");
                } while (curr().value != ">");
                eat(">", "Expected a '>' after generic parameters");
            }
            // pos.end = previous().pos.end;
            res->setLoc(pos);
            if (curr().value == ";")
            {
                eat(TokenType::Symbol);
                res->is_opaque = true;
                return res;
            }
            eat("{", "Expected '{' before structure declaration");
            while (curr().name != "R_CBRA" && curr().type_ != EOFile)
            {
                currTy.first = eat(TokenType::Identifier).value;
                eat("@", "Need a type for the structure member");
                currTy.second = parse_type();
                res->types.push_back(currTy);
                while (curr().value == ",")
                {
                    eat(TokenType::Symbol);
                    currTy.first = eat(TokenType::Identifier).value;
                    eat("@", "Need a type for the structure member");
                    currTy.second = parse_type();
                    res->types.push_back(currTy);
                }
            }
            eat("}", "Expected '}' after structure declaration");
            res->is_opaque = false;
            return res;
        }

        ast::Stmt *parse_if_stmt()
        {
            eat(TokenType::Keyword);
            ast::Expr* condition = parse_expr();
            ast::Stmt *body = parse_stmt();
            ast::Stmt *elseBody = nullptr;

            if (curr().name == "ELSE")
            {
                eat(TokenType::Keyword);
                elseBody = parse_stmt();
            }

            return new ast::IfStmt(condition, body, elseBody);
        }

        ast::Stmt *parse_return_stmt()
        {
            auto pos = curr().pos;
            ast::ReturnStmt* res = nullptr;

            eat(TokenType::Keyword);
            if (curr().name != StatementTerminator)
            {
                res = new ast::ReturnStmt(parse_expr());
                res->setLoc(pos);
                return res;
            }

            res = new ast::ReturnStmt(nullptr);
            res->setLoc(pos);
            return res;
        }

        // ast::Stmt *parse_func_proto()
        // {
        //     Loc pos = eat(TokenType::Keyword).pos;

        //     ast::Type *ret_type = nullptr;
        //     std::vector<std::string> generic_params;
        //     bool variadic = variadic_flag;
        //     reset_flags();

        //     if (curr().name == "LOW")
        //     {
        //         eat(TokenType::Operator);
        //         do
        //         {
        //             generic_params.push_back(eat(TokenType::Identifier).value);
        //             if (curr().value != ">")
        //                 eat(",", "Expected a ',' or '>' after the generic type identifier");
        //         } while (curr().value != ">");
        //         eat(">", "Expected a '>' after generic parameters");
        //     }

        //     if (curr().name == "TYPE_SPEC")
        //     {
        //         eat(TokenType::Symbol);
        //         ret_type = parse_type();
        //     }

        //     FunctionSymbol *name = parse_func_symbol();

        //     std::vector<ast::Expr* > args;
        //     std::vector<bsc::triplet<ast::IdentifierExpr *, ast::Type *, bool>> params;

        //     if (curr().name == "L_PAR")
        //     {
        //         eat("(", "Expected a '('");

        //         if (curr().name != "R_PAR")
        //         {
        //             do
        //             {
        //                 bool is_ref = false;
        //                 if (curr().name == "BW_AND")
        //                 {
        //                     is_ref = true;
        //                     advance();
        //                 }
        //                 ast::IdentifierExpr *param_name = parse_identifier_expr();
        //                 ast::Type *param_ty = nullptr;
        //                 if (curr().name == "TYPE_SPEC")
        //                 {
        //                     eat(TokenType::Symbol);
        //                     param_ty = parse_type();
        //                 }
        //                 params.push_back(bsc::triplet<ast::IdentifierExpr *, ast::Type *, bool>(param_name, param_ty, is_ref));
        //                 if (curr().name != "COMMA")
        //                     break;

        //             } while (eat(TokenType::Symbol).name == "COMMA");
        //         }
        //         // pos.end = eat(")", "Expected a ')'").pos.end;
        //     }

        //     if (curr().value == "->")
        //         throw_syntax_err("Functions return type are annotated after the `funct` keyword with the `@` symbol");

        //     DEBUG << "FUNC ARGS SIZE: " << args.size() << std::endl;

        //     FuncProtoStmt *res = new FuncProtoStmt(params, name, ret_type, variadic, generic_params);
        //     res->setLoc(pos);

        //     return res;
        // }

        // FunctionSymbol *parse_func_symbol()
        // {
        //     if (curr().type_ == TokenType::TokenType::String)
        //     {
        //         auto res = new StringFn(eat(TokenType::String).value);
        //         res->position = previous().pos;
        //         return res;
        //     }

        //     ast::Type *base_type = parse_type();
        //     BaseFn *base = new BaseFn(base_type);
        //     base->position = base_type->position;

        //     if (curr().name == "SCOPE")
        //     {
        //         eat(TokenType::Operator);
        //         std::string right = eat(TokenType::Identifier).value;
        //         auto res = new MethodImplFn(base, right);
        //         res->position = base->position;
        //         res->position.end = previous().pos.end;
        //         return res;
        //     }

        //     return base;
        // }

        // ast::Stmt *parse_func_def()
        // {
        //     FuncProtoStmt *proto = bsc::getDerivedFromBase<ast::Stmt, FuncProtoStmt>(parse_func_proto());
        //     std::vector<ast::Stmt *> body;

        //     if (curr().name == StatementTerminator)
        //         return proto;

        //     else if (curr().name == "EQ")
        //     {
        //         advance();
        //         ast::Expr* e = parse_expr();
        //         body.push_back(
        //             new ast::ReturnStmt(e, e->position));

        //         if (curr().name != StatementTerminator)
        //             throw_syntax_err("Expected a ';' after the direct function", ";");

        //         advance();
        //     }
        //     else
        //         body = parse_block();

        //     FuncDefStmt *fn = new FuncDefStmt(proto, body);
        //     fn->position = proto->position;
        //     fn->end_pos = previous().pos;

        //     return fn;
        // }

        ast::Stmt *parse_var_decl()
        {
            Loc pos = curr().pos;
            const bool is_constant = eat(TokenType::Keyword).name == "CONST";
            ast::Type *var_type = nullptr;

            // if (global_flag && curr().name != "TYPE_SPEC")
            // {
            //     throw_syntax_err("Global variables need to be typed");
            // }

            if (curr().name == "TYPE_SPEC")
            {
                eat(TokenType::Symbol);
                var_type = parse_type();
            }

            // pos.end = curr().pos.end;
            std::string identifier = eat(TokenType::Identifier).value;
            if (curr().name == eliz::StatementTerminator)
            {
                if (is_constant)
                    throw_syntax_err("Expected a value for the constant variable");

                return new VarDeclStmt(is_constant, global_flag, var_type, identifier, nullptr, pos);
            }
            eat(ElizTokens["EQ"].second, "Expected '=' or ';' after the variable identifier", "=");
            return new VarDeclStmt(
                is_constant, global_flag, var_type, identifier, parse_expr(), pos);
        }

        ast::Expr* parse_expr() {
            return parse_assign_expr();
        }

        ast::Expr* parse_assign_expr()
        {
            Loc pos = curr().pos;
            ast::Expr* left = parse_logicalOR_expr();

            if (
                curr().name == "EQ" ||
                curr().name == "PL_EQ" ||
                curr().name == "MI_EQ" ||
                curr().name == "TI_EQ" ||
                curr().name == "DI_EQ")
            {
                Token op = eat(TokenType::Operator);
                ast::Expr* value = parse_assign_expr();
                // pos.end = previous().pos.end;
                return new AssignExpr(left, value, op, pos);
            }

            return left;
        }

        ast::Expr* parse_logicalOR_expr() {
            ast::Expr* left = parse_logicalAND_expr();

            while (curr().value == "||")
            {
                Token op = advance();
                ast::Expr* right = parse_logicalAND_expr();
                left = new ast::BinaryExpr(
                    left, right, op);
            }

            return left;
        }

        ast::Expr* parse_logicalAND_expr() {
            ast::Expr* left = parse_equality_expr();

            while (curr().name == "AND")
            {
                Token op = advance();
                ast::Expr* right = parse_equality_expr();
                left = new ast::BinaryExpr(
                    left, right, op
                );
            }

            return left;
        }

        ast::Expr* parse_equality_expr()
        {
            ast::Expr* left = parse_comparison_expr();

            while (curr().name == "EQ_EQ" || curr().name == "NOT_EQ")
            {
                Token op = advance();
                ast::Expr* right = parse_comparison_expr();
                left = new ast::BinaryExpr(
                    left, right, op);
            }

            return left;
        }

        ast::Expr* parse_comparison_expr() {
            ast::Expr* left = parse_bitwise_shift_expr();

            while (curr().value == ">=" ||
                    curr().value == "<=" ||
                    curr().value == ">" ||
                    curr().value == "<")
            {
                Token op = advance();
                ast::Expr* right = parse_bitwise_shift_expr();
                left = new ast::BinaryExpr(
                    left, right, op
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

            DEBUG << "Token merge: [" << tks.size() << "]\n";

            std::string tval;
            for (Token t : tks)
            {
                tval.append(t.value);
            }

            DEBUG << "Token merge: " << tval << "\n";

            // if (is_valid_token(tval)) {
            Loc pos = tks.front().pos;
            // pos.end = tks.back().pos.end;
            TokenType type = getTokenType(tval) == TokenType::Undefined ? tks.front().type_ : getTokenType(tval);
            std::string name = getTokenName(tval);

            DEBUG << "Token found: " << (int)type << " | " << name << "\n";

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
                    op = advance().value();
                else
                {
                    op = merge({});
                    op.name = "BW_RSHIFT";
                    advance();
                    advance();
                }

                ast::Expr* right = parse_additive_expr();
                left = new ast::BinaryExpr(left, right, op);
            }

            return left;
        }

        ast::Expr* parse_additive_expr()
        {
            ast::Expr* left = parse_multiplicative_expr();

            while (curr().value == "+" || curr().value == "-")
            {
                Token op = advance();
                ast::Expr* right = parse_multiplicative_expr();
                left = new ast::BinaryExpr(
                    left, right, op);
            }

            return left;
        }

        ast::Expr* parse_multiplicative_expr()
        {
            ast::Expr* left = parse_sizeof_expr();

            while (curr().name == "MUL" || curr().name == "DIV" || curr().name == "MOD")
            {
                Token op = advance();
                ast::Expr* right = parse_sizeof_expr();
                // Division by zero checking at parsing
                if ((op.name == "DIV" || op.name == "MOD") && right->tag == ast::Stmt::NUMERIC_LITERAL_EXPR) {
                    if (bsc::getDerivedFromBase<ast::Stmt, NumericLiteralExpr>(right)->value == 0.0)
                    {
                        Exception(ExceptionType::ExceptionType::SyntaxException, ExceptionKind::Error, "Attempt to divide by zero", right->position.file, right->position.line, left->position.start, right->position.end).log();
                        exit(EXIT_FAILURE);
                    }
                }
                left = new ast::BinaryExpr(left, right, op);
            }

            return left;
        }

        ast::Expr* parse_sizeof_expr() {
            if (curr().name == "SIZEOF") {
                Loc pos = curr().pos;
                eat(TokenType::Keyword);
                std::variant<ast::Type*, ast::Expr*> val;
                bool isexpr = true;
                if (curr().name == "TYPE_SPEC")
                {
                    eat(TokenType::Symbol);
                    val = (parse_type());
                    isexpr = false;
                }
                else
                    val = parse_unary_expr();

                // pos.end = previous().pos.end;

                if (isexpr)
                    return new SizeofExpr(std::get<ast::Expr*>(val), pos);
                else
                    return new SizeofExpr(std::get<ast::Type*>(val), pos);
            }
            return parse_unary_expr();
        }

        bool not_str(Token t) {
            return t.type_ != TokenType::String && t.type_ != TokenType::Char;
        }

        ast::Expr* parse_unary_expr()
        {
            Loc pos = curr().pos;
            if (not_str(curr()) && (curr().value == "-" || curr().value == "!" || curr().value == "&" || curr().value == "*"))
            {
                Token op = advance();
                ast::Expr* right = parse_unary_expr();
                // pos.end = right->position.end;

                right = new UnaryExpr(right, op);
                right->setLoc(pos);
                return right;
                // throw_syntax_err("Expected a '-' or '!' for unary expression");
            }
            return parse_subscript_expr();
        }

        ast::Expr* parse_subscript_expr()
        {
            debug("ast::Expr* parse_subscript_expr()");
            ast::Expr* left = parse_call_member_expr();
            while (curr().name == "L_SBRA")
            {
                eat(TokenType::Symbol);
                ast::Expr* idx = parse_expr();
                eat("]", "Expected a ']' after subscript expression");
                left = new SubscriptExpr(left, idx);
                left->position = curr().pos;
            }
            return left;
        }

        ast::Expr* parse_call_member_expr()
        {
            debug("ast::Expr* parse_call_member_expr()");
            ast::Expr* member = parse_member_expr();
            std::vector<ast::Type *> generics;

            if (member->tag != ast::Stmt::MEMBER_EXPR && member->tag != ast::Stmt::SCOPE_RES_EXPR && member->tag != ast::Stmt::IDENTIFIER_EXPR && member->tag != ast::Stmt::STRING_LITERAL_EXPR)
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

            while (curr().value == "(" && not_str(curr()))
            {
                member = parse_call_expr(member, generics);
            }

            return member;
        }

        ast::Expr* parse_call_expr(ast::Expr* caller, std::vector<ast::Type *> generics = {})
        {
            debug("ast::Expr* parse_call_expr(ast::Expr* caller)");
            ast::Expr* call_exp = new CallExpr(
                parse_args(), caller, generics);

            Loc pos = caller->position;

            // We get the last position because the parse_args() function
            // already ate the '(...)' after the caller
            // pos.end = previous().pos.end;

            call_exp->setLoc(pos);
            return call_exp;
        }

        ast::Expr* parse_scope_res()
        {
            debug("ast::Expr* parse_scope_res()");
            ast::Expr* left = parse_primary_expr();
            Loc pos = left->position;

            while (curr().name == "SCOPE")
            {
                eat(TokenType::Operator);
                auto right = parse_primary_expr();
                left = new ScopeResolutionExpr(left, right);
                // pos.end = right->position.end;
                left->setLoc(pos);
            }

            return left;
        }

        const std::string match_closing_pair(std::string left) const
        {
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
            return (_tok_iter - 1 != _tok_stream.end() ? *(_tok_iter - 1) : curr());
        }

        Token next() {
            return (_tok_iter + 1 != _tok_stream.end() ? *(_tok_iter + 1) : curr());
        }

        ast::Expr* parse_member_expr() {
            debug("ast::Expr* parse_member_expr()");
            ast::Expr* object = parse_scope_res();
            Loc pos = object->position;

            while (curr().name == "DOT") {
                eat(TokenType::Symbol);
                ast::Expr* prop;

                prop = parse_primary_expr();
                if (prop->tag != ast::Stmt::IDENTIFIER_EXPR)
                {
                    throw_syntax_err("The member to access must always be an identifier");
                }
                // pos.end = prop->position.end;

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
            id->position = ident.pos;

            if (id->symbol.size() >= 45)
                Exception(ExceptionType::SyntaxException, ExceptionKind::Warning, "The identifier is too long", ident.pos).log();

            return id;
        }

        ast::Expr* parse_numeric_expr() {
            debug("[TokenType::Numeric] ast::Expr* parse_primary_expr()");

            Token number = eat(TokenType::Numeric);
            std::string num = number.value;

            try
            {
                if (std::count(num.begin(), num.end(), '.') >= 1)
                    return new ast::NumericLiteralExpr(std::stod(num), true, number.pos);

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

                return new ast::NumericLiteralExpr((double)val, false, number.pos);
            }
            catch (std::out_of_range &e) {
                Exception(ExceptionType::SyntaxException, ExceptionKind::Error, "Number too large to handle", number.pos).log();
                exit(EXIT_FAILURE);
            }
        }

        ast::Expr* parse_primary_expr()
        {
            debug("ast::Expr* parse_primary_expr()");
            auto tk = curr().type_;
            auto pos = curr().pos;

            if (tk == TokenType::Identifier)
                return parse_identifier_expr();

            else if (tk == TokenType::Numeric)
                return parse_numeric_expr();

            else if (tk == TokenType::String)
            {
                debug("[TokenType::String] ast::Expr* parse_primary_expr()");
                return new ast::StringLiteralExpr(encode_str(eat(TokenType::String).value), pos);
            }
            else if (tk == TokenType::Keyword && (curr().name == "TRUE" || curr().name == "FALSE"))
            {
                debug("[BOOLEAN] ast::Expr* parse_primary_expr()");
                return new ast::BoolLiteralExpr(eat(TokenType::Keyword).name == "TRUE", pos);
            }
            else if (tk == TokenType::Symbol && curr().name == "L_PAR")
            {
                debug("[PAREN] ast::Expr* parse_primary_expr()");
                eat(TokenType::Symbol);
                ast::Expr* val = parse_expr();
                eat(")", "Unexpected Token found inside parentheses");
                return val;
            }
            else if (tk == TokenType::Symbol && curr().name == "L_CBRA")
            {
                debug("[INIT LIST] ast::Expr* parse_primary_expr()");

                eat(TokenType::Symbol);
                ast::InitListExpr* res = new ast::InitListExpr;
                res->setLoc(curr().pos);

                while (curr().name != "R_CBRA" && curr().type_ != EOFile)
                {
                    res->values.push_back(parse_expr());
                    while (curr().name == "COMMA")
                    {
                        eat(TokenType::Symbol);
                        res->values.push_back(parse_expr());
                    }
                }

                eat("}", "Expected a '}' after the initializer list");
                return res;
            }
            else if (tk == TokenType::Symbol && curr().value == "@")
                return parse_struct_literal();

            else if (tk == TokenType::Keyword && curr().name == "NULL")
                return new ast::NullExpr(eat(TokenType::Keyword).pos);

            else if (tk == TokenType::Keyword && curr().value == "if")
                return parse_if_expr();

            else if (tk == TokenType::Char)
                return new ast::CharExpr(encode_str(eat(TokenType::Char).value).front(), pos);

            // TODO built-ins expressions (BIE)
            // else if (curr().name == "HASH") {

            // }

            else
            {
                throw_syntax_err("Unexpected Token '" + curr().value + "'");
            }
        }

        ast::Expr* parse_if_expr() {
            Loc pos = eat(TokenType::Keyword).pos;
            ast::Expr* cond = parse_expr();
            ast::Expr* then_value = parse_expr();
            if (curr().type_ != TokenType::Keyword && curr().value != "else")
            {
                Exception(ExceptionType::SyntaxException, ExceptionKind::Error, "Expected a 'else' after the if value", curr().pos.file, curr().pos.line, curr().pos.start, curr().pos.end).log();
                exit(EXIT_FAILURE);
            }
            eat(TokenType::Keyword);
            ast::Expr* else_value = parse_expr();
            // pos.end = else_value->position.end;
            return new IfExpr(cond, then_value, else_value, pos);
        }

        // ast::Expr* parse_struct_literal() {
        //     debug("ast::Expr* parse_struct_literal()");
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
        //         std::pair<std::string, ast::Expr* > field;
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
            std::vector<ast::Expr* > empty_arr;
            // empty_arr.push_back(new ast::Expr());
            std::vector<ast::Expr* > args = curr().value == ")"
                                            ? empty_arr
                                            : parse_args_list();
            eat(")", "Expected a ')'");
            return args;
        }

        std::vector<ast::Expr*> parse_args_list() {
            std::vector<ast::Expr* > args;
            args.push_back(parse_expr());

            while (curr().value == ",")
            {
                eat(TokenType::Symbol);
                args.push_back(parse_expr());
            }

            return args;
        }

        ast::Type *parse_type() {
            debug("[BEGIN] ast::Type *parse_type()");
            Loc pos = curr().pos;
            if (curr().name == "L_SBRA")
            {
                eat(TokenType::Symbol);
                uint32_t arrSize = 0;
                ast::Type* elType = nullptr;
                if (curr().value != "]")
                {
                    auto tmp = eat(TokenType::Numeric);
                    if (std::count(tmp.value.begin(), tmp.value.end(), '.') >= 1)
                        throw_warn("Use of a floating point value while expecting a constant");

                    if (std::stoi(tmp.value) == 0)
                        throw_syntax_err("Array types must be sized or unsized, not 0-sized");

                    arrSize = std::stoi(tmp.value);
                }
                eat("]", "Expected a ']' or a size for the array type");

                elType = parse_type();
                if (!elType)
                    throw_syntax_err("Expected a type for the array");

                // // pos.end = elType->position.end;
                auto res = new ast::ArrayType(elType, arrSize);
                res->setLoc(pos);
                return res;
            }
            else if (curr().name == "MUL") {
                eat(TokenType::Operator);
                ast::Type* pointedTo = parse_type();
                // // pos.end = pointedTo->position.end;
                auto res = new PointerType(pointedTo);
                res->setLoc(pos);
                return res;
            }
            else if (curr().name == "L_PAR")
            {
                eat(TokenType::Symbol);
                std::vector<ast::Type *> tys;
                do
                {
                    tys.push_back(parse_type());
                    if (curr().name != "R_PAR")
                    {
                        eat(",", "Expected a ',' as type separator, in tuple type");
                    }
                } while (curr().name != "R_PAR" && curr().type_ != EOFile);
                // pos.end = eat(")", "Expected a ')' to close the tuple type").pos.end;
                auto res = new TupleType(tys);
                res->setLoc(pos);
                return res;
            }
            else if (curr().type_ == TokenType::Identifier)
            {
                ast::BaseType* base = new ast::BaseType(eat(TokenType::Identifier).value);
                base->setLoc(pos);
                // Base Type parsing
                if (curr().value != "<")
                    return base;

                // Generic Type parsing
                // e.g: vector<i32>
                std::vector<ast::Type*> generic_params;

                eat(TokenType::Operator);

                do
                {
                    generic_params.push_back(parse_type());
                    if (curr().value != ">")
                        eat(",", "Expected a ',' or '>' after the generic parameter");
                } while (curr().value != ">");

                // pos.end = eat(TokenType::Operator).pos.end;

                auto res = new GenericTy(base, generic_params);
                res->setLoc(pos);
                return res;
            }
            else
            {
                throw_syntax_err("Unexpected Token '" + curr().value + "' while expecting a type");
            }
        }

        std::string encode_str(std::string s)
        {
            std::string res;
            for (std::string::iterator it = s.begin(); it != s.end();)
            {
                char c = *it;
                it++;
                if (c == '\\' && it != s.end())
                {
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
                        auto tmp = prev.pos.start + std::distance(s.begin(), it);
                        Exception(
                            ExceptionType::ExceptionType::SyntaxException,
                            ExceptionKind::Warning,
                            "Unknown escape sequence: '\\" + std::string(1, *it) + "'",
                            prev.pos.file,
                            prev.pos.line,
                            tmp,
                            tmp + 2)
                            .log();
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
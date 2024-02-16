#pragma once

namespace eliz
{
    namespace AST
    {
        Program *ast = new Program;
        node_attr global_attr;

        class Parser
        {
        private:
            TokenStream tok_list;
            std::string file;
            TokenStream::iterator curtok_ptr{tok_list.begin()};
            eliz::Token curtok{*curtok_ptr};
            Module *parent_module{nullptr};

            /* Flags */
            bool global_flag{false};
            bool variadic_flag{false};

        public:
            Parser() = default;
            Parser(TokenStream TokenList, std::string Filename)
                : tok_list(TokenList), file(Filename)
            {
                curtok_ptr = tok_list.begin();
                curtok = tok_list.front();
            }

            eliz::Token advance()
            {
                curtok_ptr++;
                curtok = *curtok_ptr;
                return *(curtok_ptr - 1);
            }

            size_t get_pos()
            {
                return std::distance(tok_list.begin(), curtok_ptr) + 1;
            }

            bool isEOF()
            {
                return curtok.type_ == EOFILE;
            }

            Program *produceAST()
            {
                debug("Program *produceAST()");
                Program *prog = new Program(NodePos(0, 0, file));
                Stmt *statement = nullptr;
                while (!isEOF())
                {
                    debug("inside the produceAST() loop");
                    statement = parse_stmt();
                    if (statement != nullptr)
                        prog->body.push_back(statement);
                }
                prog->position.end = statement->position.end;
                debug("after Program *produceAST()");
                return prog;
            }

            void reset_flags()
            {
                global_flag = false;
                variadic_flag = false;
            }

            // Returns a pair containing the attribute
            // itself and a bool to signal if
            // it is global or not
            std::pair<node_attr, bool> parse_attr()
            {
                eat("#", "Expected a '#' for declaring attributes");
                std::string closing_brace;
                node_attr base;

                if (curtok.name != "L_PAR" && curtok.name != "L_SBRA")
                    throw_syntax_err("Expected a '(' or '[' after the '#' for specifying the attributes");

                closing_brace = curtok.name == "L_PAR" ? "R_PAR" : "R_SBRA";
                advance();

                node_attr &attr = closing_brace == "R_SBRA" ? global_attr : base;

                while (curtok.name != closing_brace)
                {
                    std::string attr_name = advance().value;
                    std::variant<bool, EType *> attr_value = true;

                    if (curtok.name == "COLON")
                    {
                        eat(":", "Expected a ':' after the attribute name");

                        std::array<std::string, 1> TYPE_ATTRIBUTES = {
                            "default_ret_type"};

                        std::array<std::string, 1> BOOL_ATTRIBUTES = {
                            "entry"};

                        if (std::count(TYPE_ATTRIBUTES.begin(), TYPE_ATTRIBUTES.end(), attr_name) >= 1)
                        {
                            attr_value = parse_type();
                            attr.setAttr(attr_name, std::get<EType *>(attr_value));
                        }
                        else if (std::count(BOOL_ATTRIBUTES.begin(), BOOL_ATTRIBUTES.end(), attr_name) >= 1)
                        {
                            attr_value = eat(KEYWORD).value == "true";
                            attr.setAttr(attr_name, std::get<bool>(attr_value));
                        }
                        else
                        {
                            throw_syntax_err("Unknown attribute: '" + attr_name + "'");
                        }
                    }

                    if (curtok.name != closing_brace)
                        eat(";", "Expected a ';' for separating attributes");
                }

                advance();
                return (std::make_pair(attr, (
                                                 closing_brace == "R_SBRA")));
            }

            void parse_flags()
            {
                if (curtok.name == "GLOBAL")
                {
                    global_flag = true;
                    eat(KEYWORD);
                }
                else if (curtok.name == "VARIADIC")
                {
                    variadic_flag = true;
                    eat(KEYWORD);
                }
            }

            Stmt *parse_stmt()
            {
                debug("BEGINNING END OF parse_stmt()");

                Stmt *res;
                node_attr attr;

                // Parses attributes
                while (curtok.name == "HASH")
                {
                    auto the_attr = parse_attr();
                    if (!the_attr.second)
                        attr = the_attr.first;
                }

                parse_flags();

                if (curtok.name == "VAR" || curtok.name == "CONST")
                    res = parse_var_decl();

                else if (curtok.name == "FUNCT")
                    res = parse_func_def();

                else if (curtok.name == "RETURN")
                    res = parse_return_stmt();

                else if (curtok.name == "IF")
                    res = parse_if_stmt();

                else if (curtok.name == "STRUCT")
                    res = parse_struct_decl();

                else if (curtok.name == "WHILE")
                    res = parse_while_stmt();

                else if (curtok.name == "ALIAS")
                    res = parse_alias_stmt();

                else if (curtok.name == "IMPORT")
                    res = parse_import_stmt();

                // else if (curtok.name == "NAMESPACE")
                //     res = parse_namespace();

                else if (curtok.name == "CONTINUE")
                    res = parse_continue_stmt();

                else if (curtok.name == "BREAK")
                    res = parse_break_stmt();

                else if (curtok.name == "MODULE")
                    res = parse_module_decl();

                else if (curtok.name == "DEFER")
                    res = parse_defer_stmt();

                else if (curtok.name == "L_CBRA")
                    res = parse_block_stmt();

                else
                    res = parse_expr();

                std::vector<Stmt::NodeKind> doesNotExpectSemi{
                    Stmt::FUNC_DEF_STMT,
                    Stmt::IF_STMT,
                    Stmt::BLOCK_STMT,
                    Stmt::WHILE_STMT,
                    Stmt::STRUCT_DECL_STMT,
                    Stmt::DEFER_STMT};

                if (std::find(doesNotExpectSemi.begin(), doesNotExpectSemi.end(), res->tag) == doesNotExpectSemi.end())
                {
                    if (curtok.value == TOKENS[eliz::END_OF_EXPR].second /* The semi-colon (;) */ && curtok.type_ != EOFILE)
                        advance();

                    //! Now optional semi-colon
                    // else
                    // {
                    //     Exception(SYNTAX_EXCEPTION, false, "Expected a ';' before '" + curtok_ptr->value + "', right after '" + previous().value + "'", previous().pos.file, previous().pos.line, previous().pos.end, previous().pos.end + 1, ";").log();
                    //     exit(EXIT_FAILURE);
                    // }
                }

                debug("END OF parse_stmt()");
                res->attr = attr;
                reset_flags();
                return res;
            }

            Stmt *parse_defer_stmt()
            {
                NodePos pos = eat(KEYWORD).pos;
                Stmt *body = parse_stmt();
                pos.end = body->position.end;
                return new DeferStmt(body, pos);
            }

            Stmt *parse_module_decl();

            Stmt *parse_break_stmt()
            {
                return new BreakStmt(eat(KEYWORD).pos);
            }

            Stmt *parse_continue_stmt()
            {
                return new ContinueStmt(eat(KEYWORD).pos);
            }

            std::vector<Stmt *> parse_block()
            {
                std::vector<Stmt *> res;
                if (curtok.name == "L_CBRA")
                {
                    eat(SYMBOL);
                    while (curtok.name != "R_CBRA" && curtok.type_ != EOFILE)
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

            Stmt *parse_block_stmt()
            {
                NodePos pos = curtok.pos;
                auto res = new BlockStmt(parse_block());
                res->position = pos;
                return res;
            }

            Stmt *parse_import_stmt()
            {
                auto pos = eat(KEYWORD).pos;
                ImportStmt *res = new ImportStmt(eat(STRING).value);
                res->position = pos;
                return res;
            }

            Stmt *parse_alias_stmt()
            {
                eat(KEYWORD);
                std::string id = eat(IDENTIFIER).value;
                EType *ty = parse_type();
                return new AliasStmt(id, ty);
            }

            Stmt *parse_while_stmt()
            {
                eat(KEYWORD);
                Expr *condition = parse_expr();
                Stmt *body = parse_stmt();

                return new WhileStmt(condition, body);
            }

            Stmt *parse_struct_decl()
            {
                NodePos pos = eat(KEYWORD).pos;
                StructDeclStmt *res = new StructDeclStmt;
                auto id = eat(IDENTIFIER);
                res->name = id.value;
                if (res->name.size() < 2)
                {
                    Exception(ExceptionType::SYNTAX_EXCEPTION, Exception::WARNING, "Structure identifier too short", id.pos.file, id.pos.line, id.pos.start, id.pos.end).log();
                }
                std::pair<std::string, EType *> currTy;
                if (curtok.value == "<")
                {
                    eat(OPERATOR);
                    do
                    {
                        res->generic_params.push_back(eat(IDENTIFIER).value);
                        if (curtok.value != ">")
                            eat(",", "Expected a ',' or '>' after the generic type identifier");
                    } while (curtok.value != ">");
                    eat(">", "Expected a '>' after generic parameters");
                }
                pos.end = previous().pos.end;
                res->position = pos;
                if (curtok.value == ";")
                {
                    eat(SYMBOL);
                    res->is_opaque = true;
                    return res;
                }
                eat("{", "Expected '{' before structure declaration");
                while (curtok.name != "R_CBRA" && curtok.type_ != EOFILE)
                {
                    currTy.first = eat(IDENTIFIER).value;
                    eat("@", "Need a type for the structure member");
                    currTy.second = parse_type();
                    res->types.push_back(currTy);
                    while (curtok.value == ",")
                    {
                        eat(SYMBOL);
                        currTy.first = eat(IDENTIFIER).value;
                        eat("@", "Need a type for the structure member");
                        currTy.second = parse_type();
                        res->types.push_back(currTy);
                    }
                }
                eat("}", "Expected '}' after structure declaration");
                res->is_opaque = false;
                return res;
            }

            Stmt *parse_if_stmt()
            {
                eat(KEYWORD);
                Expr *condition = parse_expr();
                Stmt *body = parse_stmt();
                Stmt *elseBody = nullptr;

                if (curtok.name == "ELSE")
                {
                    eat(KEYWORD);
                    elseBody = parse_stmt();
                }

                return new IfStmt(condition, body, elseBody);
            }

            Stmt *parse_return_stmt()
            {
                auto pos = curtok.pos;
                ReturnStmt *res = nullptr;

                eat(KEYWORD);
                if (curtok.name != END_OF_EXPR)
                {
                    res = new ReturnStmt(parse_expr());
                    res->position = pos;
                    return res;
                }

                res = new ReturnStmt(nullptr);
                res->position = pos;
                return res;
            }

            Stmt *parse_func_proto()
            {
                NodePos pos = eat(KEYWORD).pos;

                EType *ret_type = nullptr;
                std::vector<std::string> generic_params;
                bool variadic = variadic_flag;
                reset_flags();

                if (curtok.name == "LOW")
                {
                    eat(OPERATOR);
                    do
                    {
                        generic_params.push_back(eat(IDENTIFIER).value);
                        if (curtok.value != ">")
                            eat(",", "Expected a ',' or '>' after the generic type identifier");
                    } while (curtok.value != ">");
                    eat(">", "Expected a '>' after generic parameters");
                }

                if (curtok.name == "TYPE_SPEC")
                {
                    eat(SYMBOL);
                    ret_type = parse_type();
                }

                FunctionSymbol *name = parse_func_symbol();

                std::vector<Expr *> args;
                std::vector<bsc::triplet<IdentifierExpr *, EType *, bool>> params;

                if (curtok.name == "L_PAR")
                {
                    eat("(", "Expected a '('");

                    if (curtok.name != "R_PAR")
                    {
                        do
                        {
                            bool is_ref = false;
                            if (curtok.name == "BW_AND")
                            {
                                is_ref = true;
                                advance();
                            }
                            IdentifierExpr *param_name = parse_identifier_expr();
                            EType *param_ty = nullptr;
                            if (curtok.name == "TYPE_SPEC")
                            {
                                eat(SYMBOL);
                                param_ty = parse_type();
                            }
                            params.push_back(bsc::triplet<IdentifierExpr *, EType *, bool>(param_name, param_ty, is_ref));
                            if (curtok.name != "COMMA")
                                break;

                        } while (eat(SYMBOL).name == "COMMA");
                    }
                    pos.end = eat(")", "Expected a ')'").pos.end;
                }

                if (curtok.value == "->")
                    throw_syntax_err("Functions return type are annotated after the `funct` keyword with the `@` symbol");

                DEBUG << "FUNC ARGS SIZE: " << args.size() << std::endl;

                FuncProtoStmt *res = new FuncProtoStmt(params, name, ret_type, variadic, generic_params);
                res->position = pos;

                return res;
            }

            FunctionSymbol *parse_func_symbol()
            {
                if (curtok.type_ == token_types::STRING)
                {
                    auto res = new StringFn(eat(STRING).value);
                    res->position = previous().pos;
                    return res;
                }

                EType *base_type = parse_type();
                BaseFn *base = new BaseFn(base_type);
                base->position = base_type->position;

                if (curtok.name == "SCOPE")
                {
                    eat(OPERATOR);
                    std::string right = eat(IDENTIFIER).value;
                    auto res = new MethodImplFn(base, right);
                    res->position = base->position;
                    res->position.end = previous().pos.end;
                    return res;
                }

                return base;
            }

            Stmt *parse_func_def()
            {
                FuncProtoStmt *proto = bsc::getDerivedFromBase<Stmt, FuncProtoStmt>(parse_func_proto());
                std::vector<Stmt *> body;

                if (curtok.name == END_OF_EXPR)
                    return proto;

                else if (curtok.name == "EQ")
                {
                    advance();
                    Expr *e = parse_expr();
                    body.push_back(
                        new ReturnStmt(e, e->position));

                    if (curtok.name != END_OF_EXPR)
                        throw_syntax_err("Expected a ';' after the direct function", ";");

                    advance();
                }
                else
                    body = parse_block();

                FuncDefStmt *fn = new FuncDefStmt(proto, body);
                fn->position = proto->position;
                fn->end_pos = previous().pos;

                return fn;
            }

            Stmt *parse_var_decl()
            {
                NodePos pos = curtok.pos;
                const bool is_constant = eat(KEYWORD).name == "CONST";
                EType *var_type = nullptr;

                if (global_flag && curtok.name != "TYPE_SPEC")
                {
                    throw_syntax_err("Global variables need to be typed");
                }

                if (curtok.name == "TYPE_SPEC")
                {
                    eat(SYMBOL);
                    var_type = parse_type();
                }

                pos.end = curtok.pos.end;
                std::string identifier = eat(IDENTIFIER).value;
                if (curtok.name == eliz::END_OF_EXPR)
                {
                    if (is_constant)
                        throw_syntax_err("Expected a value for the constant variable");

                    return new VarDeclStmt(is_constant, global_flag, var_type, identifier, nullptr, pos);
                }
                eat(TOKENS["EQ"].second, "Expected '=' or ';' after the variable identifier", "=");
                return new VarDeclStmt(
                    is_constant, global_flag, var_type, identifier, parse_expr(), pos);
            }

            Expr *parse_expr()
            {
                return parse_assign_expr();
            }

            Expr *parse_assign_expr()
            {
                NodePos pos = curtok.pos;
                Expr *left = parse_logicalOR_expr();

                if (
                    curtok.name == "EQ" ||
                    curtok.name == "PL_EQ" ||
                    curtok.name == "MI_EQ" ||
                    curtok.name == "TI_EQ" ||
                    curtok.name == "DI_EQ")
                {
                    Token op = eat(OPERATOR);
                    Expr *value = parse_assign_expr();
                    pos.end = previous().pos.end;
                    return new AssignExpr(left, value, op, pos);
                }

                return left;
            }

            Expr *parse_logicalOR_expr()
            {
                Expr *left = parse_logicalAND_expr();

                while (curtok.value == "||")
                {
                    Token op = advance();
                    Expr *right = parse_logicalAND_expr();
                    left = new BinaryExpr(
                        left, right, op);
                }

                return left;
            }

            Expr *parse_logicalAND_expr()
            {
                Expr *left = parse_equality_expr();

                while (curtok.name == "AND")
                {
                    Token op = advance();
                    Expr *right = parse_equality_expr();
                    left = new BinaryExpr(
                        left, right, op);
                }

                return left;
            }

            Expr *parse_equality_expr()
            {
                Expr *left = parse_comparison_expr();

                while (curtok.name == "EQ_EQ" || curtok.name == "NOT_EQ")
                {
                    Token op = advance();
                    Expr *right = parse_comparison_expr();
                    left = new BinaryExpr(
                        left, right, op);
                }

                return left;
            }

            Expr *parse_comparison_expr()
            {
                Expr *left = parse_bitwise_shift_expr();

                while (curtok.value == ">=" ||
                       curtok.value == "<=" ||
                       curtok.value == ">" ||
                       curtok.value == "<")
                {
                    Token op = advance();
                    Expr *right = parse_bitwise_shift_expr();
                    left = new BinaryExpr(
                        left, right, op);
                }

                return left;
            }

            Token merge(std::vector<Token> tks)
            {

                if (tks.empty())
                {
                    tks.push_back(curtok);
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
                NodePos pos = tks.front().pos;
                pos.end = tks.back().pos.end;
                token_types type = getTokenType(tval) == token_types::UNDEFINED ? tks.front().type_ : getTokenType(tval);
                std::string name = getTokenName(tval);

                DEBUG << "Token found: " << (int)type << " | " << name << "\n";

                return Token{
                    type,
                    tval,
                    name,
                    pos};
                // } else {
                //     DEBUG << "Token not found!\n";
                //     return tks.front();
                // }
            }

            Expr *parse_bitwise_shift_expr()
            {
                Expr *left = parse_additive_expr();

                // if (/*Right Shift*/ curtok.value == ">" && next().value == ">")

                while (curtok.name == "BW_LSHIFT" || merge({}).value == ">>")
                {
                    Token op;

                    if (curtok.name == "BW_LSHIFT")
                    {
                        op = advance();
                    }
                    else
                    {
                        op = merge({});
                        op.name = "BW_RSHIFT";
                        advance();
                        advance();
                    }

                    Expr *right = parse_additive_expr();
                    left = new BinaryExpr(left, right, op);
                }

                return left;
            }

            Expr *parse_additive_expr()
            {
                Expr *left = parse_multiplicative_expr();

                while (curtok.value == "+" || curtok.value == "-")
                {
                    Token op = advance();
                    Expr *right = parse_multiplicative_expr();
                    left = new BinaryExpr(
                        left, right, op);
                }

                return left;
            }

            Expr *parse_multiplicative_expr()
            {
                Expr *left = parse_sizeof_expr();

                while (curtok.name == "MUL" || curtok.name == "DIV" || curtok.name == "MOD")
                {
                    Token op = advance();
                    Expr *right = parse_sizeof_expr();
                    // Division by zero checking at parsing
                    if ((op.name == "DIV" || op.name == "MOD") && right->tag == Stmt::NUMERIC_LITERAL_EXPR)
                    {
                        if (bsc::getDerivedFromBase<Stmt, NumericLiteralExpr>(right)->value == 0.0)
                        {
                            Exception(ExceptionType::SYNTAX_EXCEPTION, Exception::ERR, "Attempt to divide by zero", right->position.file, right->position.line, left->position.start, right->position.end).log();
                            exit(EXIT_FAILURE);
                        }
                    }
                    left = new BinaryExpr(left, right, op);
                }

                return left;
            }

            Expr *parse_sizeof_expr()
            {
                if (curtok.name == "SIZEOF")
                {
                    NodePos pos = curtok.pos;
                    eat(KEYWORD);
                    std::variant<EType *, Expr *> val;
                    bool isexpr = true;
                    if (curtok.name == "TYPE_SPEC")
                    {
                        eat(SYMBOL);
                        val = (parse_type());
                        isexpr = false;
                    }
                    else
                        val = parse_unary_expr();

                    pos.end = previous().pos.end;

                    if (isexpr)
                        return new SizeofExpr(std::get<Expr *>(val), pos);
                    else
                        return new SizeofExpr(std::get<EType *>(val), pos);
                }
                return parse_unary_expr();
            }

            bool not_str(Token t)
            {
                return t.type_ != STRING && t.type_ != CHAR;
            }

            Expr *parse_unary_expr()
            {
                NodePos pos = curtok.pos;
                if (not_str(curtok) && (curtok.value == "-" || curtok.value == "!" || curtok.value == "&" || curtok.value == "*"))
                {
                    Token op = advance();
                    Expr *right = parse_unary_expr();
                    pos.end = right->position.end;

                    right = new UnaryExpr(right, op);
                    right->position = pos;
                    return right;
                    // throw_syntax_err("Expected a '-' or '!' for unary expression");
                }
                return parse_subscript_expr();
            }

            Expr *parse_subscript_expr()
            {
                debug("Expr *parse_subscript_expr()");
                Expr *left = parse_call_member_expr();
                while (curtok.name == "L_SBRA")
                {
                    eat(SYMBOL);
                    Expr *idx = parse_expr();
                    eat("]", "Expected a ']' after subscript expression");
                    left = new SubscriptExpr(left, idx);
                    left->position = curtok.pos;
                }
                return left;
            }

            Expr *parse_call_member_expr()
            {
                debug("Expr *parse_call_member_expr()");
                Expr *member = parse_member_expr();
                std::vector<EType *> generics;

                if (member->tag != Stmt::MEMBER_EXPR && member->tag != Stmt::SCOPE_RES_EXPR && member->tag != Stmt::IDENTIFIER_EXPR && member->tag != Stmt::STRING_LITERAL_EXPR)
                    return member;

                // I want this to be possible:
                // builder.build().unwrap()

                // Generic type parameters parsing
                if (not_str(curtok) && curtok.value == "!" && next().value == "<")
                {
                    eat(SYMBOL);
                    eat(OPERATOR);
                    do
                    {
                        generics.push_back(parse_type());
                        if (curtok.value != ">")
                            eat(",", "Expected a ',' or '>' after the generic parameter");
                    } while (curtok.value != ">");
                    eat(">", "Expected a '>' after generic parameters");
                }

                while (curtok.value == "(" && not_str(curtok))
                {
                    member = parse_call_expr(member, generics);
                }

                return member;
            }

            Expr *parse_call_expr(Expr *caller, std::vector<EType *> generics = {})
            {
                debug("Expr *parse_call_expr(Expr *caller)");
                Expr *call_exp = new CallExpr(
                    parse_args(), caller, generics);

                NodePos pos = caller->position;

                // We get the last position because the parse_args() function
                // already ate the '(...)' after the caller
                pos.end = previous().pos.end;

                call_exp->position = pos;
                return call_exp;
            }

            Expr *parse_scope_res()
            {
                debug("Expr *parse_scope_res()");
                Expr *left = parse_primary_expr();
                NodePos pos = left->position;

                while (curtok.name == "SCOPE")
                {
                    eat(OPERATOR);
                    auto right = parse_primary_expr();
                    left = new ScopeResolutionExpr(left, right);
                    pos.end = right->position.end;
                    left->position = pos;
                }

                return left;
            }

            std::string match_closing_pair(std::string left) const
            {
                if (left == "{")
                    return "}";
                else if (left == "(")
                    return ")";
                else if (left == "[")
                    return "]";

                return "<unknown-opening>";
            }

            Token previous()
            {
                return (curtok_ptr - 1 != this->tok_list.end() ? *(curtok_ptr - 1) : curtok);
            }

            Token next()
            {
                return (curtok_ptr + 1 != this->tok_list.end() ? *(curtok_ptr + 1) : curtok);
            }

            Expr *parse_member_expr()
            {
                debug("Expr *parse_member_expr()");
                Expr *object = parse_scope_res();
                NodePos pos = object->position;

                while (curtok.name == "DOT")
                {
                    eat(SYMBOL);
                    Expr *prop;

                    prop = parse_primary_expr();
                    if (prop->tag != Stmt::IDENTIFIER_EXPR)
                    {
                        throw_syntax_err("The member to access must always be an identifier");
                    }
                    pos.end = prop->position.end;

                    object = new MemberExpr(
                        object,
                        prop);
                    object->position = pos;
                }

                return object;
            }

            IdentifierExpr *parse_identifier_expr()
            {
                debug("[IDENTIFIER] Expr *parse_primary_expr()");
                Token ident = eat(IDENTIFIER);
                auto id = new IdentifierExpr(ident.value);
                id->position = ident.pos;

                if (id->symbol.size() >= 45)
                    Exception(ExceptionType::SYNTAX_EXCEPTION, Exception::WARNING, "The identifier is too long", ident.pos.file, ident.pos.line, ident.pos.start, ident.pos.start).log();

                return id;
            }

            Expr *parse_numeric_expr()
            {
                debug("[CONSTANT] Expr *parse_primary_expr()");

                Token number = eat(CONSTANT);
                std::string num = number.value;

                try
                {
                    if (std::count(num.begin(), num.end(), '.') >= 1)
                        return new NumericLiteralExpr(std::stod(num), true, number.pos);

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

                    return new NumericLiteralExpr((double)val, false, number.pos);
                }
                catch (std::out_of_range &e)
                {
                    Exception(ExceptionType::SYNTAX_EXCEPTION, Exception::ERR, "Number too large to handle", number.pos.file, number.pos.line, number.pos.start, number.pos.end).log();
                    exit(EXIT_FAILURE);
                }
            }

            Expr *parse_primary_expr()
            {
                debug("Expr *parse_primary_expr()");
                auto tk = curtok.type_;
                auto pos = curtok.pos;

                if (tk == IDENTIFIER)
                    return parse_identifier_expr();

                else if (tk == CONSTANT)
                    return parse_numeric_expr();

                else if (tk == STRING)
                {
                    debug("[STRING] Expr *parse_primary_expr()");
                    return new StringLiteralExpr(encode_str(eat(STRING).value), pos);
                }
                else if (tk == KEYWORD && (curtok.name == "TRUE" || curtok.name == "FALSE"))
                {
                    debug("[BOOLEAN] Expr *parse_primary_expr()");
                    return new BoolLiteralExpr(eat(KEYWORD).name == "TRUE", pos);
                }
                else if (tk == SYMBOL && curtok.name == "L_PAR")
                {
                    debug("[PAREN] Expr *parse_primary_expr()");
                    eat(SYMBOL);
                    Expr *val = parse_expr();
                    eat(")", "Unexpected Token found inside parentheses");
                    return val;
                }
                else if (tk == SYMBOL && curtok.name == "L_CBRA")
                {
                    debug("[INIT LIST] Expr *parse_primary_expr()");

                    eat(SYMBOL);
                    InitListExpr *res = new InitListExpr();
                    res->position = curtok.pos;
                    while (curtok.name != "R_CBRA" && curtok.type_ != EOFILE)
                    {
                        res->values.push_back(parse_expr());
                        while (curtok.name == "COMMA")
                        {
                            eat(SYMBOL);
                            res->values.push_back(parse_expr());
                        }
                    }
                    eat("}", "Expected a '}' after the initializer list");
                    return res;
                }
                else if (tk == SYMBOL && curtok.value == "@")
                    return parse_struct_literal();

                else if (tk == KEYWORD && curtok.name == "NULL")
                    return new NullExpr(eat(KEYWORD).pos);

                else if (tk == KEYWORD && curtok.value == "if")
                    return parse_if_expr();

                else if (tk == CHAR)
                    return new CharExpr(encode_str(eat(CHAR).value).front(), pos);

                // TODO built-ins expressions (BIE)
                // else if (curtok.name == "HASH") {

                // }

                else
                {
                    throw_syntax_err("Unexpected Token '" + curtok.value + "'");
                }
            }

            Expr *parse_if_expr()
            {
                NodePos pos = eat(KEYWORD).pos;
                Expr *cond = parse_expr();
                Expr *then_value = parse_expr();
                if (curtok.type_ != KEYWORD && curtok.value != "else")
                {
                    Exception(SYNTAX_EXCEPTION, Exception::ERR, "Expected a 'else' after the if value", curtok.pos.file, curtok.pos.line, curtok.pos.start, curtok.pos.end).log();
                    exit(EXIT_FAILURE);
                }
                eat(KEYWORD);
                Expr *else_value = parse_expr();
                pos.end = else_value->position.end;
                return new IfExpr(cond, then_value, else_value, pos);
            }

            Expr *parse_struct_literal()
            {
                debug("Expr *parse_struct_literal()");
                auto pos = eat(SYMBOL).pos;
                std::map<std::string, Expr *> res_map;
                EType *str_type = parse_type();
                pos.end = previous().pos.end;
                bool isunnamed = false;
                Token opening_token;

                if (curtok.name == "L_PAR" || curtok.name == "L_CBRA")
                    opening_token = eat(SYMBOL);

                else
                    throw_syntax_err("Expected a '{' or a '(' after the structure literal type");

                debug("[LOOP] Expr *parse_struct_literal()");
                uint64_t counter = 0;

                if (opening_token.name == "L_PAR")
                    isunnamed = true;

                while (curtok.name != getTokenName(match_closing_pair(opening_token.value)) && curtok.type_ != EOFILE)
                {
                    std::pair<std::string, Expr *> field;
                    field.first = std::to_string(counter);
                    if (!isunnamed)
                    {
                        field.first = eat(IDENTIFIER).value;
                        eat(":", "Expected a ':' after struct field name, in struct literal");
                    }
                    field.second = parse_expr();
                    res_map.insert(res_map.end(), field);
                    debug("Field of struct literal counter: " + std::to_string(counter) + "\n");
                    if (curtok.value != match_closing_pair(opening_token.value))
                    {
                        eat(",", "Expected a ',' or a '" + match_closing_pair(opening_token.value) + "' after the field value, in the structure literal");
                    }

                    counter++;
                }
                eat(match_closing_pair(opening_token.value), "Expected a '" + match_closing_pair(opening_token.value) + "' after the structure literal");
                debug("\n[END] COUNTER: " + std::to_string(counter + 1) + " Expr *parse_struct_literal()\n");

                bool is_const = true;

                for (auto &p : res_map)
                {
                    if (p.second->tag != Stmt::NUMERIC_LITERAL_EXPR)
                        is_const = false;
                }

                return new StructLiteralExpr(str_type, res_map, isunnamed, false, is_const, pos);
            }

            std::vector<Expr *> parse_args()
            {
                eat("(", "Expected a '('");
                std::vector<Expr *> empty_arr;
                // empty_arr.push_back(new Expr());
                std::vector<Expr *> args = curtok.value == ")"
                                               ? empty_arr
                                               : parse_args_list();
                eat(")", "Expected a ')'");
                return args;
            }

            std::vector<Expr *> parse_args_list()
            {
                std::vector<Expr *> args;
                args.push_back(parse_expr());

                while (curtok.value == ",")
                {
                    eat(SYMBOL);
                    args.push_back(parse_expr());
                }

                return args;
            }

            EType *parse_type()
            {
                debug("[BEGIN] EType *parse_type()");
                NodePos pos = curtok.pos;
                if (curtok.name == "L_SBRA")
                {
                    eat(SYMBOL);
                    uint32_t arrSize = 0;
                    EType *elType = nullptr;
                    if (curtok.value != "]")
                    {
                        auto tmp = eat(CONSTANT);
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

                    pos.end = elType->position.end;
                    auto res = new ArrayOf(elType, arrSize);
                    res->position = pos;
                    return res;
                }
                else if (curtok.name == "MUL")
                {
                    eat(OPERATOR);
                    EType *pointedTo = parse_type();
                    pos.end = pointedTo->position.end;
                    auto res = new PointerTo(pointedTo);
                    res->position = pos;
                    return res;
                }
                else if (curtok.name == "L_PAR")
                {
                    eat(SYMBOL);
                    std::vector<EType *> tys;
                    do
                    {
                        tys.push_back(parse_type());
                        if (curtok.name != "R_PAR")
                        {
                            eat(",", "Expected a ',' as type separator, in tuple type");
                        }
                    } while (curtok.name != "R_PAR" && curtok.type_ != EOFILE);
                    pos.end = eat(")", "Expected a ')' to close the tuple type").pos.end;
                    auto res = new TupleTy(tys);
                    res->position = pos;
                    return res;
                }
                else if (curtok.type_ == IDENTIFIER)
                {
                    BaseType *base = new BaseType(eat(IDENTIFIER).value);
                    base->position = pos;
                    // Base Type parsing
                    if (curtok.value != "<")
                        return base;

                    // Generic Type parsing
                    // e.g: vector<i32>
                    std::vector<EType *> generic_params;

                    eat(OPERATOR);

                    do
                    {
                        generic_params.push_back(parse_type());
                        if (curtok.value != ">")
                            eat(",", "Expected a ',' or '>' after the generic parameter");
                    } while (curtok.value != ">");

                    pos.end = eat(OPERATOR).pos.end;

                    auto res = new GenericTy(base, generic_params);
                    res->position = pos;
                    return res;
                }
                else
                {
                    throw_syntax_err("Unexpected Token '" + curtok.value + "' while expecting a type");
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
                                ExceptionType::SYNTAX_EXCEPTION,
                                Exception::WARNING,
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

            NodePos get_pos_between(Expr *l, Expr *r)
            {
                return NodePos(l->position.line, l->position.start, r->position.end, l->position.file);
            }

            void throw_syntax_err(std::string m, std::optional<std::string> h = std::nullopt)
            {
                Exception(SYNTAX_EXCEPTION, Exception::ERR, m, curtok.pos.file, curtok.pos.line, curtok.pos.start, curtok.pos.end, h).log();
                exit(EXIT_FAILURE);
            }

            void throw_warn(std::string m)
            {
                Exception(SYNTAX_EXCEPTION, Exception::WARNING, m, file, curtok.pos.line, curtok.pos.start).log();
            }

            Token eat(token_types Type)
            {
                debug("INSIDE THE eat() function: token_types Type: " + std::to_string((int)Type));
                if (curtok.type_ == EOFILE)
                {
                    debug("INSIDE THE first `if` of eat() function: token_types Type");

                    Exception(SYNTAX_EXCEPTION, Exception::ERR, std::string("Expected a '" + eliz::TOKEN_TYPE_TO_STRING[Type] + "' before the end of file"), file, curtok.pos.line, curtok.pos.start, curtok.pos.end).log();
                    exit(EXIT_FAILURE);
                }

                if (curtok.type_ == Type)
                {
                    return advance();
                }
                else
                {
                    Exception(SYNTAX_EXCEPTION, Exception::ERR, std::string("Unexpected Token '" + (curtok.type_ == STRING ? "\"" + curtok.value + "\"" : curtok.value) + "' (" + bsc::toLower(TOKEN_TYPE_TO_STRING[curtok.type_]) + ") while expecting a" + (bsc::startsWithVowel(TOKEN_TYPE_TO_STRING[Type]) ? "n " : " ") + bsc::toLower(TOKEN_TYPE_TO_STRING[Type])), file, curtok.pos.line, curtok.pos.start, curtok.pos.end).log();
                    exit(EXIT_FAILURE);
                }
                debug("END OF THE eat() function: token_types Type");
            }
            Token eat(std::string Value, std::string Message, std::optional<std::string> HelpMsg = std::nullopt)
            {
                debug("INSIDE THE eat() function: std::string Value, std::string Message; Pos: " + curtok.pos.toString());

                if (curtok.value == Value && curtok.type_ != EOFILE)
                    return advance();

                else
                {
                    Exception(SYNTAX_EXCEPTION, Exception::ERR, std::string(Message), file, curtok.pos.line, curtok.pos.start, curtok.pos.end, HelpMsg).log();
                    exit(EXIT_FAILURE);
                }
                debug("END OF THE eat() function: std::string Value, std::string Message");
            }

            void set_parent_module(eliz::Module *);
        };
    }
}
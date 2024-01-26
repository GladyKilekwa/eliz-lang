#pragma once
namespace eliz
{
    program *ast = new program;
    node_attr global_attr;

    class Parser
    {
    public:
        Parser() = default;
        Parser(token_list TokenList, std::string Filename)
            : tok_list(TokenList), file(Filename)
        {
            curtok_ptr = tok_list.begin();
            curtok = *curtok_ptr;
        }

        eliz::token advance()
        {
            curtok_ptr++;
            curtok = *curtok_ptr;
            return *(curtok_ptr - 1);
        }

        size_t get_pos()
        {
            return std::distance(tok_list.begin(), curtok_ptr) + 1;
        }

        bool is_eof()
        {
            return curtok.type_ == EOFILE;
        }

        program *produce_ast()
        {
            debug("program *produce_ast()");
            program *prog = new program(node_pos(0, 0, file));
            stmt *statement = nullptr;
            while (!is_eof())
            {
                debug("inside the produce_ast() loop");
                statement = parse_stmt();
                if (statement != nullptr)
                    prog->body.push_back(statement);
            }
            prog->position.end = statement->position.end;
            debug("after program *produce_ast()");
            return prog;
        }

        void clear_flags()
        {
            GlobalFlag = false;
            VariadicFnFlag = false;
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
                GlobalFlag = true;
                eat(KEYWORD);
            }
            else if (curtok.name == "VARIADIC")
            {
                VariadicFnFlag = true;
                eat(KEYWORD);
            }
        }

        stmt *parse_stmt()
        {
            debug("BEGINNING END OF parse_stmt()");

            stmt *res;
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

            else if (curtok.name == "NAMESPACE")
                res = parse_namespace();

            else if (curtok.name == "CONTINUE")
                res = parse_continue_stmt();

            else if (curtok.name == "BREAK")
                res = parse_break_stmt();

            else if (curtok.name == "MODULE")
                res = parse_module_decl();

            else if (curtok.name == "DEFER")
                res = parse_defer_stmt();

            else if (curtok.value == "{")
                res = parse_block_stmt();

            else
                res = parse_expr();

            std::vector<stmt::node_kind> doesNotExpectSemi{
                stmt::FUNC_DEF_STMT,
                stmt::IF_STMT,
                stmt::BLOCK_STMT,
                stmt::NAMESPACE_DECL,
                stmt::WHILE_STMT,
                stmt::STRUCT_DECL_STMT,
                stmt::DEFER_STMT
            };

            if (std::find(doesNotExpectSemi.begin(), doesNotExpectSemi.end(), res->tag) == doesNotExpectSemi.end())
            {
                if (curtok.value == TOKENS[eliz::END_OF_EXPR].second /* The semi-colon (;) */ && curtok.type_ != EOFILE)
                    advance();

                else
                {
                    Exception(SYNTAX_EXCEPTION, false, "Expected a ';' before '" + (curtok_ptr)->value + "', right after '" + previous().value + "'", previous().pos.file, previous().pos.line, previous().pos.end, previous().pos.end + 1, ";").log();
                    exit(EXIT_FAILURE);
                }
            }

            debug("END OF parse_stmt()");
            res->attr = attr;
            clear_flags();
            return res;
        }

        stmt *parse_defer_stmt() {
            node_pos pos = eat(KEYWORD).pos;
            stmt* body = parse_stmt();
            pos.end = body->position.end;
            return new defer_stmt(body, pos);
        }

        stmt *parse_module_decl();

        stmt *parse_break_stmt()
        {
            return new break_stmt(eat(KEYWORD).pos);
        }

        stmt *parse_continue_stmt()
        {
            return new continue_stmt(eat(KEYWORD).pos);
        }

        stmt *parse_namespace()
        {
            node_pos pos = eat(KEYWORD).pos;
            token id = eat(IDENTIFIER);
            identifier_expr *name = parse_identifier_expr();
            name->position = id.pos;
            pos.end = id.pos.end;

            std::vector<stmt *> body = parse_block();

            namespace_decl *res = new namespace_decl(name, body);
            res->position = pos;

            return res;
        }

        std::vector<stmt *> parse_block()
        {
            std::vector<stmt *> res;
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

        stmt *parse_block_stmt()
        {
            node_pos pos = curtok.pos;
            auto res = new block_stmt(parse_block());
            res->position = pos;
            return res;
        }

        stmt *parse_import_stmt()
        {
            auto pos = eat(KEYWORD).pos;
            import_stmt *res = new import_stmt(eat(STRING).value);
            res->position = pos;
            return res;
        }

        stmt *parse_alias_stmt()
        {
            eat(KEYWORD);
            std::string id = eat(IDENTIFIER).value;
            EType *ty = parse_type();
            return new alias_stmt(id, ty);
        }

        stmt *parse_while_stmt()
        {
            eat(KEYWORD);
            expr *condition = parse_expr();
            stmt *body = parse_stmt();

            return new while_stmt(condition, body);
        }

        stmt *parse_struct_decl()
        {
            node_pos pos = eat(KEYWORD).pos;
            struct_decl_stmt *res = new struct_decl_stmt;
            auto id = eat(IDENTIFIER);
            res->name = id.value;
            if (res->name.size() < 2)
            {
                Exception(ExceptionType::SYNTAX_EXCEPTION, true, "Structure identifier too short", id.pos.file, id.pos.line, id.pos.start, id.pos.end).log();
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

        stmt *parse_if_stmt()
        {
            eat(KEYWORD);
            expr *condition = parse_expr();
            stmt *body = parse_stmt();
            stmt *elseBody = nullptr;

            if (curtok.name == "ELSE")
            {
                eat(KEYWORD);
                elseBody = parse_stmt();
            }

            return new if_stmt(condition, body, elseBody);
        }

        stmt *parse_return_stmt()
        {
            auto pos = curtok.pos;
            return_stmt *res = nullptr;

            eat(KEYWORD);
            if (curtok.name != END_OF_EXPR)
            {
                res = new return_stmt(parse_expr());
                res->position = pos;
                return res;
            }

            res = new return_stmt(nullptr);
            res->position = pos;
            return res;
        }

        stmt *parse_func_proto()
        {
            node_pos pos = eat(KEYWORD).pos;

            EType *ret_type = nullptr;
            std::vector<std::string> generic_params;
            bool variadic = VariadicFnFlag;
            clear_flags();

            if (curtok.value == "<")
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

            std::vector<expr *> args;
            std::vector<bsc::triplet<identifier_expr *, EType *, bool>> params;

            if (curtok.name == "L_PAR")
            {
                eat("(", "Expected a '('");

                if (curtok.name != "R_PAR")
                {
                    do
                    {
                        bool is_ref = false;
                        if (curtok.value == "&")
                        {
                            is_ref = true;
                            advance();
                        }
                        identifier_expr *param_name = parse_identifier_expr();
                        EType *param_ty = nullptr;
                        if (curtok.name == "TYPE_SPEC")
                        {
                            eat(SYMBOL);
                            param_ty = parse_type();
                        }
                        params.push_back(bsc::triplet<identifier_expr *, EType *, bool>(param_name, param_ty, is_ref));
                        if (curtok.name != "COMMA")
                            break;

                    } while (eat(SYMBOL).name == "COMMA");
                }
                pos.end = eat(")", "Expected a ')'").pos.end;
            }

            if (curtok.value == "->")
            {
                throw_syntax_err("Functions return type are mentionned after the 'funct' keyword; e.g: \"funct@...\"");
            }

            DEBUG << "FUNC ARGS SIZE: " << args.size() << std::endl;

            func_proto_stmt *res = new func_proto_stmt(params, name, ret_type, variadic, generic_params);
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

        stmt *parse_func_def()
        {
            func_proto_stmt *proto = bsc::getDerivedFromBase<stmt, func_proto_stmt>(parse_func_proto());
            std::vector<stmt *> body;

            if (curtok.name == END_OF_EXPR)
                return proto;

            else if (curtok.name == "EQ")
            {
                advance();
                expr *e = parse_expr();
                body.push_back(
                    new return_stmt(e, e->position));

                if (curtok.name != END_OF_EXPR)
                {
                    throw_syntax_err("Expected a ';' after the direct function", ";");
                }

                advance();
            }
            else
                body = parse_block();

            func_def_stmt *fn = new func_def_stmt(proto, body);
            fn->position = proto->position;

            return fn;
        }

        stmt *parse_var_decl()
        {
            node_pos pos = curtok.pos;
            const bool is_constant = eat(KEYWORD).name == "CONST";
            EType *var_type = nullptr;

            if (GlobalFlag && curtok.name != "TYPE_SPEC") {
                throw_syntax_err("A global variable need to be typed");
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

                return new var_decl_stmt(is_constant, GlobalFlag, var_type, identifier, nullptr, pos);
            }
            eat(TOKENS["EQ"].second, "Expected '=' or ';' after the variable identifier", "=");
            return new var_decl_stmt(
                is_constant, GlobalFlag, var_type, identifier, parse_expr(), pos);
        }

        expr *parse_expr()
        {
            return parse_assign_expr();
        }

        expr *parse_assign_expr()
        {
            node_pos pos = curtok.pos;
            expr *left = parse_logicalOR_expr();

            if (
                curtok.name == "EQ" ||
                curtok.name == "PL_EQ" ||
                curtok.name == "MI_EQ" ||
                curtok.name == "TI_EQ" ||
                curtok.name == "DI_EQ")
            {
                token op = eat(OPERATOR);
                expr *value = parse_assign_expr();
                pos.end = previous().pos.end;
                return new assign_expr(left, value, op, pos);
            }

            return left;
        }

        expr *parse_logicalOR_expr()
        {
            expr *left = parse_logicalAND_expr();

            while (curtok.value == "||")
            {
                token op = advance();
                expr *right = parse_logicalAND_expr();
                left = new binary_expr(
                    left, right, op);
            }

            return left;
        }

        expr *parse_logicalAND_expr()
        {
            expr *left = parse_equality_expr();

            while (curtok.value == "&&")
            {
                token op = advance();
                expr *right = parse_equality_expr();
                left = new binary_expr(
                    left, right, op);
            }

            return left;
        }

        expr *parse_equality_expr()
        {
            expr *left = parse_comparison_expr();

            while (curtok.value == "==" || curtok.value == "!=")
            {
                token op = advance();
                expr *right = parse_comparison_expr();
                left = new binary_expr(
                    left, right, op);
            }

            return left;
        }

        expr *parse_comparison_expr()
        {
            expr *left = parse_bitwise_shift_expr();

            while (curtok.value == ">=" ||
                   curtok.value == "<=" ||
                   curtok.value == ">" ||
                   curtok.value == "<")
            {
                token op = advance();
                expr *right = parse_bitwise_shift_expr();
                left = new binary_expr(
                    left, right, op);
            }

            return left;
        }

        token merge(std::vector<token> tks)
        {

            if (tks.empty())
            {
                tks.push_back(curtok);
                tks.push_back(next());
            }

            DEBUG << "Token merge: [" << tks.size() << "]\n";

            std::string tval;
            for (token t : tks)
            {
                tval.append(t.value);
            }

            DEBUG << "Token merge: " << tval << "\n";

            // if (is_valid_token(tval)) {
            node_pos pos = tks.front().pos;
            pos.end = tks.back().pos.end;
            token_types type = get_token_type(tval) == token_types::UNDEFINED ? tks.front().type_ : get_token_type(tval);
            std::string name = get_token_name(tval);

            DEBUG << "Token found: " << (int) type << " | " << name << "\n";

            return token{
                type,
                tval,
                name,
                pos
            };
            // } else {
            //     DEBUG << "Token not found!\n";
            //     return tks.front();
            // }
        }

        expr *parse_bitwise_shift_expr()
        {
            expr *left = parse_additive_expr();

            // if (/*Right Shift*/ curtok.value == ">" && next().value == ">")

            while (curtok.name == "BW_LSHIFT" || merge({}).value == ">>")
            {
                token op;

                if (curtok.name == "BW_LSHIFT") {
                    op = advance();
                } else {
                    op = merge({});
                    op.name = "BW_RSHIFT";
                    advance();
                    advance();
                }

                expr *right = parse_additive_expr();
                left = new binary_expr(left, right, op);
            }

            return left;
        }

        expr *parse_additive_expr()
        {
            expr *left = parse_multiplicative_expr();

            while (curtok.value == "+" || curtok.value == "-")
            {
                token op = advance();
                expr *right = parse_multiplicative_expr();
                left = new binary_expr(
                    left, right, op);
            }

            return left;
        }

        expr *parse_multiplicative_expr()
        {
            expr *left = parse_sizeof_expr();

            while (curtok.name == "MUL" || curtok.name == "DIV" || curtok.name == "MOD")
            {
                token op = advance();
                expr *right = parse_sizeof_expr();
                // Division by zero checking at parsing
                if ((op.name == "DIV" || op.name == "MOD") && right->tag == stmt::NUMERIC_LITERAL_EXPR)
                {
                    if (bsc::getDerivedFromBase<stmt, numeric_literal_expr>(right)->value == 0.0)
                    {
                        Exception(ExceptionType::SYNTAX_EXCEPTION, false, "Attempt to divide by zero", right->position.file, right->position.line, left->position.start, right->position.end).log();
                        exit(EXIT_FAILURE);
                    }
                }
                left = new binary_expr(left, right, op);
            }

            return left;
        }

        expr *parse_sizeof_expr()
        {
            if (curtok.name == "SIZEOF")
            {
                node_pos pos = curtok.pos;
                eat(KEYWORD);
                std::variant<EType *, expr *> val;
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
                    return new sizeof_expr(std::get<expr *>(val), pos);
                else
                    return new sizeof_expr(std::get<EType *>(val), pos);
            }
            return parse_unary_expr();
        }

        bool not_str(token t)
        {
            return t.type_ != STRING && t.type_ != CHAR;
        }

        expr *parse_unary_expr()
        {
            node_pos pos = curtok.pos;
            if (not_str(curtok) && (curtok.value == "-" || curtok.value == "!" || curtok.value == "&" || curtok.value == "*"))
            {
                token op = advance();
                expr *right = parse_unary_expr();
                pos.end = right->position.end;

                right = new unary_expr(right, op);
                right->position = pos;
                return right;
                // throw_syntax_err("Expected a '-' or '!' for unary expression");
            }
            return parse_subscript_expr();
        }

        expr *parse_subscript_expr()
        {
            debug("expr *parse_subscript_expr()");
            expr *left = parse_call_member_expr();
            while (curtok.name == "L_SBRA")
            {
                eat(SYMBOL);
                expr *idx = parse_expr();
                eat("]", "Expected a ']' after subscript expression");
                left = new subscript_expr(left, idx);
                left->position = curtok.pos;
            }
            return left;
        }

        expr *parse_call_member_expr()
        {
            debug("expr *parse_call_member_expr()");
            expr *member = parse_member_expr();
            std::vector<EType *> generics;

            if (member->tag != stmt::MEMBER_EXPR && member->tag != stmt::SCOPE_RES_EXPR && member->tag != stmt::IDENTIFIER_EXPR && member->tag != stmt::STRING_LITERAL_EXPR)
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

        expr *parse_call_expr(expr *caller, std::vector<EType *> generics = {})
        {
            debug("expr *parse_call_expr(expr *caller)");
            expr *call_exp = new call_expr(
                parse_args(), caller, generics);

            node_pos pos = caller->position;

            // We get the last position because the parse_args() function
            // already ate the '(...)' after the caller
            pos.end = previous().pos.end;

            call_exp->position = pos;
            return call_exp;
        }

        expr *parse_scope_res()
        {
            debug("expr *parse_scope_res()");
            expr *left = parse_primary_expr();
            node_pos pos = left->position;

            while (curtok.name == "SCOPE")
            {
                eat(OPERATOR);
                auto right = parse_primary_expr();
                left = new scope_resolution(left, right);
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

        token previous()
        {
            return (curtok_ptr - 1 != this->tok_list.end() ? *(curtok_ptr - 1) : curtok);
        }

        token next()
        {
            return (curtok_ptr + 1 != this->tok_list.end() ? *(curtok_ptr + 1) : curtok);
        }

        expr *parse_member_expr()
        {
            debug("expr *parse_member_expr()");
            expr *object = parse_scope_res();
            node_pos pos = object->position;

            while (curtok.name == "DOT")
            {
                eat(SYMBOL);
                expr *prop;

                prop = parse_primary_expr();
                if (prop->tag != stmt::IDENTIFIER_EXPR)
                {
                    throw_syntax_err("The member to access must always be an identifier");
                }
                pos.end = prop->position.end;

                object = new member_expr(
                    object,
                    prop);
                object->position = pos;
            }

            return object;
        }

        identifier_expr *parse_identifier_expr()
        {
            debug("[IDENTIFIER] expr *parse_primary_expr()");
            token ident = eat(IDENTIFIER);
            auto id = new identifier_expr(ident.value);
            id->position = ident.pos;

            if (id->symbol.size() >= 45)
                Exception(ExceptionType::SYNTAX_EXCEPTION, true, "The identifier is too long", ident.pos.file, ident.pos.line, ident.pos.start, ident.pos.start).log();

            return id;
        }

        expr *parse_numeric_expr()
        {
            debug("[CONSTANT] expr *parse_primary_expr()");

            token number = eat(CONSTANT);
            std::string num = number.value;

            try
            {
                if (std::count(num.begin(), num.end(), '.') >= 1)
                    return new numeric_literal_expr(std::stod(num), true, number.pos);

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

                return new numeric_literal_expr((double)val, false, number.pos);
            }
            catch (std::out_of_range &e)
            {
                Exception(ExceptionType::SYNTAX_EXCEPTION, false, "Number too large to handle", number.pos.file, number.pos.line, number.pos.start, number.pos.end).log();
                exit(EXIT_FAILURE);
            }
        }

        expr *parse_primary_expr()
        {
            debug("expr *parse_primary_expr()");
            token tk = curtok.type_;
            auto pos = curtok.pos;

            if (tk == IDENTIFIER)
                return parse_identifier_expr();

            else if (tk == CONSTANT)
                return parse_numeric_expr();

            else if (tk == STRING)
            {
                debug("[STRING] expr *parse_primary_expr()");
                return new string_literal_expr(encode_str(eat(STRING).value), pos);
            }
            else if (tk == KEYWORD && (curtok.name == "TRUE" || curtok.name == "FALSE"))
            {
                debug("[BOOLEAN] expr *parse_primary_expr()");
                return new bool_literal_expr(eat(KEYWORD).name == "TRUE", pos);
            }
            else if (tk == SYMBOL && curtok.name == "L_PAR")
            {
                debug("[PAREN] expr *parse_primary_expr()");
                eat(SYMBOL);
                expr *val = parse_expr();
                eat(")", "Unexpected token found inside parentheses");
                return val;
            }
            else if (tk == SYMBOL && curtok.name == "L_CBRA")
            {
                debug("[INIT LIST] expr *parse_primary_expr()");

                eat(SYMBOL);
                init_list_expr *res = new init_list_expr();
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
                return new null_expr(eat(KEYWORD).pos);

            else if (tk == KEYWORD && curtok.value == "if")
                return parse_if_expr();

            else if (tk == CHAR)
                return new char_expr(encode_str(eat(CHAR).value).front(), pos);

            // TODO built-ins expressions (BIE)
            // else if (curtok.name == "HASH") {

            // }

            else
            {
                throw_syntax_err("Unexpected token '" + curtok.value + "'");
            }
        }

        expr *parse_if_expr()
        {
            node_pos pos = eat(KEYWORD).pos;
            expr *cond = parse_expr();
            expr *then_value = parse_expr();
            if (curtok.type_ != KEYWORD && curtok.value != "else")
            {
                Exception(SYNTAX_EXCEPTION, false, "Expected a 'else' after the if value", curtok.pos.file, curtok.pos.line, curtok.pos.start, curtok.pos.end).log();
                exit(EXIT_FAILURE);
            }
            eat(KEYWORD);
            expr *else_value = parse_expr();
            pos.end = else_value->position.end;
            return new if_expr(cond, then_value, else_value, pos);
        }

        expr *parse_struct_literal()
        {
            debug("expr *parse_struct_literal()");
            auto pos = eat(SYMBOL).pos;
            std::map<std::string, expr *> res_map;
            EType *str_type = parse_type();
            pos.end = previous().pos.end;
            bool isunnamed = false;
            token opening_token;

            if (curtok.name == "L_PAR" || curtok.name == "L_CBRA")
                opening_token = eat(SYMBOL);

            else
                throw_syntax_err("Expected a '{' or a '(' after the structure literal type");

            debug("[LOOP] expr *parse_struct_literal()");
            uint64_t counter = 0;

            if (opening_token.name == "L_PAR")
                isunnamed = true;

            while (curtok.name != get_token_name(match_closing_pair(opening_token.value)) && curtok.type_ != EOFILE)
            {
                std::pair<std::string, expr *> field;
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
            debug("\n[END] COUNTER: " + std::to_string(counter + 1) + " expr *parse_struct_literal()\n");

            bool is_const = true;

            for (auto &p : res_map)
            {
                if (p.second->tag != stmt::NUMERIC_LITERAL_EXPR)
                    is_const = false;
            }

            return new struct_literal_expr(str_type, res_map, isunnamed, false, is_const, pos);
        }

        std::vector<expr *> parse_args()
        {
            eat("(", "Expected a '('");
            std::vector<expr *> empty_arr;
            // empty_arr.push_back(new expr());
            std::vector<expr *> args = curtok.value == ")"
                                           ? empty_arr
                                           : parse_args_list();
            eat(")", "Expected a ')'");
            return args;
        }

        std::vector<expr *> parse_args_list()
        {
            std::vector<expr *> args;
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
            node_pos pos = curtok.pos;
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
                throw_syntax_err("Unexpected token '" + curtok.value + "' while expecting a type");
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
                            true,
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

        node_pos get_pos_between(expr *l, expr *r)
        {
            return node_pos(l->position.line, l->position.start, r->position.end, l->position.file);
        }

        void throw_syntax_err(std::string m, std::optional<std::string> h = std::nullopt)
        {
            Exception(SYNTAX_EXCEPTION, false, m, curtok.pos.file, curtok.pos.line, curtok.pos.start, curtok.pos.end, h).log();
            exit(EXIT_FAILURE);
        }

        void throw_warn(std::string m)
        {
            Exception(SYNTAX_EXCEPTION, 1, m, file, curtok.pos.line, curtok.pos.start).log();
        }

        token eat(token_types Type)
        {
            debug("INSIDE THE eat() function: token_types Type: " + std::to_string((int)Type));
            if (curtok.type_ == EOFILE)
            {
                debug("INSIDE THE first `if` of eat() function: token_types Type");

                Exception(SYNTAX_EXCEPTION, 0, std::string("Expected a '" + eliz::TOKEN_TYPE_TO_STRING[Type] + "' before the end of file"), file, curtok.pos.line, curtok.pos.start, curtok.pos.end).log();
                exit(EXIT_FAILURE);
            }

            if (curtok.type_ == Type)
            {
                return advance();
            }
            else
            {
                Exception(SYNTAX_EXCEPTION, 0, std::string("Unexpected token '" + (curtok.type_ == STRING ? "\"" + curtok.value + "\"" : curtok.value) + "' (" + bsc::toLower(TOKEN_TYPE_TO_STRING[curtok.type_]) + ") while expecting a" + (bsc::startsWithVowel(TOKEN_TYPE_TO_STRING[Type]) ? "n " : " ") + bsc::toLower(TOKEN_TYPE_TO_STRING[Type])), file, curtok.pos.line, curtok.pos.start, curtok.pos.end).log();
                exit(EXIT_FAILURE);
            }
            debug("END OF THE eat() function: token_types Type");
        }
        token eat(std::string Value, std::string Message, std::optional<std::string> HelpMsg = std::nullopt)
        {
            debug("INSIDE THE eat() function: std::string Value, std::string Message; Pos: " + curtok.pos.toString());

            if (curtok.value == Value && curtok.type_ != EOFILE)
                return advance();

            else
            {
                Exception(SYNTAX_EXCEPTION, 0, std::string(Message), file, curtok.pos.line, curtok.pos.start, curtok.pos.end, HelpMsg).log();
                exit(EXIT_FAILURE);
            }
            debug("END OF THE eat() function: std::string Value, std::string Message");
        }

        void set_parent_module(eliz::Module*);

    private:
        token_list tok_list;
        std::string file;
        token_list::iterator curtok_ptr{tok_list.begin()};
        eliz::token curtok{*curtok_ptr};
        Module *parent_module {nullptr};

        /* Flags */
        bool GlobalFlag{false};
        bool VariadicFnFlag{false};
    };
}
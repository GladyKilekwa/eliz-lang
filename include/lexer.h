#pragma once
namespace eliz
{
    typedef struct node_pos{
        uint64_t line    = 0;
        uint64_t start   = 0;
        uint64_t end     = 1;
        std::string file = "<file>";

        node_pos(uint64_t Line = 0, uint64_t Start = 0, uint64_t End = 0, std::string File = "<file>")
            : line(Line), start(Start), end(End), file(File) {}

        node_pos(uint64_t Line, uint64_t Start, std::string File)
            : line(Line), start(Start), file(File) {}
    } node_pos;

    enum token_types
    {
        KEYWORD,
        OPERATOR,
        SYMBOL,
        CONSTANT,
        STRING,
        IDENTIFIER,
        EOFILE,
        UNDEFINED
    };

    std::string END_OF_EXPR{"SEMI_COLON"};

    std::map<eliz::token_types, std::string>
        TOKEN_TYPE_TO_STRING{{IDENTIFIER, "IDENTIFIER"}, {KEYWORD, "KEYWORD"}, {OPERATOR, "OPERATOR"}, {SYMBOL, "SYMBOL"}, {CONSTANT, "CONSTANT"}, {STRING, "STRING"}, {EOFILE, "EOF"}};

    bsc::triplet_map<std::string, std::string, token_types>
        TOKENS{
            /* Keywords */
            {"FUNCT", "funct", KEYWORD},
            {"RETURN", "return", KEYWORD},
            {"WHILE", "while", KEYWORD},
            {"FOR", "for", KEYWORD},
            {"IF", "if", KEYWORD},
            {"ELSE", "else", KEYWORD},
            {"VAR", "var", KEYWORD},
            {"CONST", "const", KEYWORD},
            {"SWITCH", "switch", KEYWORD},
            {"CASE", "case", KEYWORD},
            {"NULL", "null", KEYWORD},
            {"TRUE", "true", KEYWORD},
            {"FALSE", "false", KEYWORD},
            {"STRUCT", "struct", KEYWORD},
            {"GLOBAL", "global", KEYWORD},
            {"DO", "do", KEYWORD},
            {"ALIAS", "alias", KEYWORD},
            {"VARIADIC", "variadic", KEYWORD},
            {"IMPORT", "import", KEYWORD},
            {"CONTINUE", "continue", KEYWORD},
            {"BREAK", "break", KEYWORD},
            {"SIZEOF", "sizeof", KEYWORD},
            /* Arithmetic tokens */
            {"OR", "||", OPERATOR},
            {"AND", "&&", OPERATOR},
            {"DOUBLE_EQ", "==", OPERATOR},
            {"NOT_EQ", "!=", OPERATOR},
            {"LOW_EQ", "<=", OPERATOR},
            {"SUP_EQ", ">=", OPERATOR},
            {"LOW", "<", OPERATOR},
            {"SUP", ">", OPERATOR},
            {"PP", "++", OPERATOR},
            {"MM", "--", OPERATOR},
            {"PL_EQ", "+=", OPERATOR},
            {"MI_EQ", "-=", OPERATOR},
            {"TI_EQ", "*=", OPERATOR},
            {"DI_EQ", "/=", OPERATOR},
            {"PLUS", "+", OPERATOR},
            {"MINUS", "-", OPERATOR},
            {"MUL", "*", OPERATOR},
            {"DIV", "/", OPERATOR},
            {"EQ", "=", OPERATOR},
            {"POW", "^", OPERATOR},
            {"ARROW", "->", OPERATOR},
            {"SCOPE", "::", OPERATOR},
            {"PIPE", "|", OPERATOR},
            /* Symbols */
            {"TYPE_SPEC", "@", SYMBOL},
            {"PERCENT", "%", SYMBOL},
            {"HASH", "#", SYMBOL},
            {"L_PAR", "(", SYMBOL},
            {"R_PAR", ")", SYMBOL},
            {"L_SBRA", "[", SYMBOL},
            {"R_SBRA", "]", SYMBOL},
            {"L_CBRA", "{", SYMBOL},
            {"R_CBRA", "}", SYMBOL},
            {"COMMA", ",", SYMBOL},
            {"DOT", ".", SYMBOL},
            {"TILDE", "~", SYMBOL},
            {"DOLLAR", "$", SYMBOL},
            {"COLON", ":", SYMBOL},
            {"SEMI_COLON", ";", SYMBOL},
            {"AMPSAND", "&", SYMBOL},
            {"BANG", "!", SYMBOL}};

    std::vector<std::string> OP_TOKENS;

    class token
    {
    public:
        eliz::token_types type_{OPERATOR};
        std::string name;
        std::string value;
        node_pos pos;

        token(token_types token_type, std::string val, std::string name_, node_pos pos_)
        {
            type_ = token_type;
            value = val;
            name = name_;
            pos = pos_;
        }
        token(token_types token_type, std::string val, node_pos pos_)
        {
            type_ = token_type;
            value = val;
            pos = pos_;
        }
        token(token_types token_type, std::string val, std::string name_)
        {
            type_ = token_type;
            value = val;
            name = name_;
        }
        token(token_types token_type, std::string val)
        {
            type_ = token_type;
            value = val;
        }
        token(token_types token_type)
        {
            type_ = token_type;
        }
        token() = default;

        bool operator==(const token t)
        {
            return (
                this->name == t.name &&
                this->type_ == t.type_ &&
                this->value == t.value
            );
        }
    };

    bool is_valid_token(std::string s_)
    {
        for (auto i : TOKENS)
        {
            if (i.second == s_)
                return true;
        }

        return false;
    }

    bool is_valid_token(char s_)
    {
        for (auto i : TOKENS)
        {
            if (i.second.size() <= 1 && char(i.second[0]) == s_)
                return true;
        }

        return false;
    }

    std::string get_token_name(std::string s_)
    {
        for (auto i : TOKENS)
        {
            if (i.second == s_)
                return i.first;
        }
        return "TOKEN_UNDEFINED";
    }

    eliz::token_types get_token_type(std::string s)
    {
        for (auto i : TOKENS)
        {
            if (i.second == s)
                return i.third;
        }
        return eliz::token_types::UNDEFINED;
    }

    bool is_member_of(std::string e_, std::vector<std::string> &l_)
    {
        for (std::string i : l_)
        {
            if (i == e_)
                return true;
        }

        return false;
    }

    class token_list : public std::vector<eliz::token>
    {
    public:
        token_list() = default;
        token_list(std::vector<eliz::token> token_list__)
        {
            for (token t : token_list__)
            {
                push_back(t);
            }
        }
    };

    token_list lex_out;

    class Lexer
    {
    public:
        std::string code;
        std::string file_name;

        Lexer() = default;
        Lexer(std::string source_code, std::string file)
            : code(source_code), file_name(file)
        {}

        Lexer(std::string source_code, const char *file)
        {
            code = source_code;
            file_name = std::string(file);
        }

        bool is_eof(token t)
        {
            return t.type_ == EOFILE;
        }

        bool is_eof(token_list::iterator t)
        {
            return t->type_ == EOFILE;
        }

        size_t get_pos(std::string s, std::string::iterator it)
        {
            return std::distance(s.begin(), it) + 1;
        }

        // Convert a character into a string
        std::string ctos(char c)
        {
            std::string s;
            s.push_back(c);
            return s;
        }

        token_list *scan(token_list &output)
        {
            token_list res;
            std::string::iterator it = code.begin();
            unsigned long line = 1;
            unsigned long col  = 0;

            #define dit *it
            #define dit1 *(it+1)
            #define dit_1 *(it-1) 
            #define incit {if(it != code.end()){ it++; col++;} else break;}
            #define notend it != code.end()
            #define _end it == code.end()
            #define get_curr_pos() node_pos(line, col, this->file_name)
            #define check_and_inc_ln() if(dit == '\n'){ line++; col = 0;}

            while(it != code.end())
            {
                if(dit == '/' && dit1 == '/')
                {
                    while(dit != '\n' && notend)
                    {
                        it++;
                    }
                }

                if(dit == '"')
                {
                    std::string str;
                    it++;
                    
                    while(dit != '"' && notend)
                    {
                        // "\""
                        if(dit == '\\' && dit1 == '"') it+=1;
                        str += dit;
                        it++;
                    }
                    
                    if(_end) {
                        eliz::Exception(eliz::ExceptionType::LEXICAL_EXCEPTION, 0, "Unterminated string", file_name, line, (line > 1 ? col - 1 : col)).log();
                        exit(1);
                    }
                    it++;
                    res.push_back(token(token_types::STRING, str, "STRING", get_curr_pos()));
                }
                
                if(isdigit(dit))
                {
                    std::string num;
                    bool is_fp = false;
                    while(isdigit(dit) || dit == '.' || dit == '_')
                    {
                        if(dit == '.')
                        {
                            if(is_fp) {
                                eliz::Exception(eliz::ExceptionType::LEXICAL_EXCEPTION, 0, "More than one dot is not allowed in a floating point value", file_name, line, col).log();
                                exit(1);
                            }
                            is_fp = true;
                        }

                        if(dit == '_') incit;

                        num += dit;
                        incit;
                    }
                    res.push_back(token(token_types::CONSTANT, num, "CONSTANT", get_curr_pos()));
                }

                if(isalpha(dit) || dit == '_')
                {
                    std::string id;
                    while(isalnum(dit) || dit == '_')
                    {
                        id += dit;
                        incit;
                    }
                    if(is_valid_token(id)) {
                        res.push_back(token(token_types::KEYWORD, id, get_token_name(id), get_curr_pos()));
                    } else res.push_back(token(token_types::IDENTIFIER, id, "IDENTIFIER", get_curr_pos()));
                }

                if(!bsc::isBlankChar(dit) && dit != '\n' && dit != '\t') {
                    if(is_valid_token(dit)) {
                        std::string sym = ctos(dit);
                        while(is_valid_token(sym+dit1))
                        {
                            sym += dit1;
                            incit;
                        }
                        res.push_back(token(get_token_type(sym), sym, get_token_name(sym), get_curr_pos()));
                    } else {
                        eliz::Exception(eliz::ExceptionType::LEXICAL_EXCEPTION, 0, "Unexpected character: '"+ctos(dit)+"'", file_name, line, col).log();
                        exit(1);
                    }
                }

                check_and_inc_ln();
                incit;
            }

            res.push_back(token(token_types::EOFILE, "<EOF>", "<EOF>", get_curr_pos()));
            output = res;
            return &res;
        }
    };
}
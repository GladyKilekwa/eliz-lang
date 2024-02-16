#pragma once

namespace eliz
{
    const char *DEFAULT_filename = "<file>";

    typedef struct NodePos
    {
        uint64_t line = 0;
        uint64_t start = 0;
        uint64_t end = 1;
        std::string file = DEFAULT_filename;

        NodePos(uint64_t Line = 0, uint64_t Start = 0, uint64_t End = 0, std::string File = DEFAULT_filename)
            : line(Line), start(Start), end(End), file(File) {}

        NodePos(uint64_t Line, uint64_t Start, std::string File)
            : line(Line), start(Start), file(File) {}

        std::string toString(bool verbose = false)
        {
            if (verbose)
                return "(" + file + ", line: " + std::to_string(line) + ", start: " + std::to_string(start) + ", end: " + std::to_string(end) + ")";

            return file + ":" + std::to_string(line) + ":" + std::to_string(start);
        }
    } NodePos;

    enum token_types
    {
        KEYWORD,
        OPERATOR,
        SYMBOL,
        CONSTANT,
        STRING,
        IDENTIFIER,
        CHAR,
        EOFILE,
        UNDEFINED
    };

    std::string END_OF_EXPR{"SEMICOLON"};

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
            {"MODULE", "module", KEYWORD},
            {"TYPE", "type", KEYWORD},
            {"DEFER", "defer", KEYWORD},
            /* Arithmetic tokens */
            {"OR", "||", OPERATOR},
            {"AND", "&&", OPERATOR},
            {"EQ_EQ", "==", OPERATOR},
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
            {"MOD", "%", OPERATOR},
            {"EQ", "=", OPERATOR},
            {"ARROW", "->", OPERATOR},
            {"SCOPE", "::", OPERATOR},
            // {"POW", "**", OPERATOR},
            {"BW_LSHIFT", "<<", OPERATOR}, // Bitwise left shift
            // {"BW_RSHIFT", ">>", OPERATOR}, // Bitwise right shift
            {"BW_NOT", "~", OPERATOR}, //  Bitwise NOT
            {"BW_XOR", "^", OPERATOR}, // Bitwise XOR
            {"BW_OR", "|", OPERATOR},  // Bitwise OR
            {"BW_AND", "&", OPERATOR}, // Bitwise AND
            {"NULLISH", "??", OPERATOR},
            /* Symbols */
            {"TYPE_SPEC", "@", SYMBOL},
            {"HASH", "#", SYMBOL},
            {"L_PAR", "(", SYMBOL},  // Left parenthesis
            {"R_PAR", ")", SYMBOL},  // Right parenthesis
            {"L_SBRA", "[", SYMBOL}, // Left square brace
            {"R_SBRA", "]", SYMBOL}, // Right square brace
            {"L_CBRA", "{", SYMBOL}, // Left curly brace
            {"R_CBRA", "}", SYMBOL}, // Right curly brace
            {"COMMA", ",", SYMBOL},
            {"DOT", ".", SYMBOL},
            {"DOLLAR", "$", SYMBOL},
            {"COLON", ":", SYMBOL},
            {"SEMICOLON", ";", SYMBOL},
            {"BANG", "!", SYMBOL},
            {"QUOTE", "'", SYMBOL},
            {"ELLIPSIS", "...", SYMBOL}};

    std::vector<std::string> OP_TOKENS;

    class Token
    {
    public:
        eliz::token_types type_{OPERATOR};
        std::string name;
        std::string value;
        NodePos pos;

        Token(token_types token_type, std::string val, std::string name_, NodePos pos_)
        {
            type_ = token_type;
            value = val;
            name = name_;
            pos = pos_;
        }

        Token() = default;

        bool operator==(const Token t)
        {
            return (
                this->name == t.name &&
                this->type_ == t.type_ &&
                this->value == t.value);
        }
    };

    bool isValidToken(std::string s_)
    {
        for (auto i : TOKENS)
        {
            if (i.second == s_)
                return true;
        }

        return false;
    }

    std::string getTokenName(std::string s_)
    {
        for (auto i : TOKENS)
        {
            if (i.second == s_)
                return i.first;
        }
        return "<undefined>";
    }

    eliz::token_types getTokenType(std::string s)
    {
        for (auto i : TOKENS)
        {
            if (i.second == s)
                return i.third;
        }
        return eliz::token_types::UNDEFINED;
    }

    class TokenStream : public std::vector<eliz::Token>
    {
    public:
        TokenStream() = default;
        TokenStream(std::vector<eliz::Token> &stream_)
        {
            this->assign(stream_.begin(), stream_.end());
        }
    };

    TokenStream lex_out;
    TokenStream NULL_TokenStream;

    class Lexer
    {
    public:
        std::string code;
        fs::path filename;

        Lexer() = default;
        Lexer(std::string source_code, fs::path file)
            : code(source_code), filename(file)
        {
        }

        bool isEOF(Token t)
        {
            return t.type_ == EOFILE;
        }

        bool isEOF(TokenStream::iterator t)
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

        TokenStream &scan(TokenStream &output = NULL_TokenStream)
        {
            // Declare a few variables to help
            // the lexing
            TokenStream res;
            std::string::iterator it = code.begin();
            unsigned long line = 1;
            unsigned long col = 0;

/* A bunch of macros to limit repetition */
// Get the current character (Dereference the iterator)
#define dit *it

// Get the next character in the stream
#define dit1 *(it + 1)

// Get the previous character in the stream
#define dit_1 *(it - 1)

// Increment the iterator if not at the end of the stream,
// otherwise end the loop
#define incit                 \
    {                         \
        if (it != code.end()) \
        {                     \
            it++;             \
            col++;            \
        }                     \
        else                  \
            break;            \
    }

// Check if we are not at the end of our stream
#define notend it != code.end()

// Check if we are at the end of our stream
#define _end it == code.end()

// Get the current Token position
#define get_curr_pos() NodePos(line, col, this->filename.string())

            // Check if the current character is a line feed,
            // if yes, then increment the line counter
            // and set the "column" at 0
            // #define check_and_inc_ln() \
//     if (dit == '\n')       \
//     {                      \
//         line++;            \
//         col = 0;           \
//     }

            // Iterate through the code (std::string)
            // character by character with an std::string::iterator
            // to lex all the tokens
            while (it != code.end())
            {
                // Skip the line if the two first
                // characters are "//"
                if (dit == '/' && dit1 == '/')
                {
                    while (dit != '\n' && notend)
                    {
                        it++;
                    }
                }

                /* String lexing */
                // Check if the character is a quote
                // then save every character in a variable
                // until it meets another quote
                if (dit == '"')
                {
                    std::string str;
                    uint64_t start = col - 1;
                    uint64_t end = 1;

                    it++;
                    col++;

                    while (dit != '"' && notend)
                    {
                        // \"
                        if (dit == '\\' && dit_1 != '\\' && dit1 == '"')
                            it++;
                        else if (dit == '\n')
                        {
                            Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "This is not a multiline string", filename.string(), line, start, end).log();
                            exit(EXIT_FAILURE);
                        }

                        str += dit;
                        incit;
                    }

                    if (_end)
                    {
                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Unterminated string", filename.string(), line, start, end).log();
                        exit(EXIT_FAILURE);
                    }

                    end = col;

                    incit;

                    res.push_back(Token(token_types::STRING, str, "<STRING>", NodePos(line, start, end, filename.string())));
                }

                /* Character lexing */
                if (dit == '\'')
                {
                    NodePos position = NodePos(line, col - 1, this->filename.string());
                    std::string c;
                    incit;

                    if (it == code.end())
                    {
                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Unterminated character literal", filename.string(), line, col - 1, col).log();
                        exit(EXIT_FAILURE);
                    }

                    c += dit;

                    if (dit == '\\')
                    {
                        incit;
                        if (it == code.end())
                        {
                            Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Unterminated character literal", filename.string(), line, col - 1, col).log();
                            exit(EXIT_FAILURE);
                        }
                        c += dit;
                    }
                    incit;

                    if (it == code.end())
                    {
                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Unterminated character literal", filename.string(), line, col - 1, col).log();
                        exit(EXIT_FAILURE);
                    }

                    if (dit != '\'')
                    {
                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Unexpected character '" + std::string(1, dit) + "' while expecting a quote", filename.string(), line, col - 1, col).log();
                        exit(EXIT_FAILURE);
                    }

                    position.end = col;
                    incit;
                    res.push_back(Token(token_types::CHAR, c, "<CHAR>", position));
                }

                /* Numeric literals lexing */
                // First, it checks if the current character
                // is a digit, if yes then it saves every
                // digit until the current character is not
                // a digit (except for separator like '_' and '.')
                if (isdigit(dit))
                {
                    NodePos pos(line, col - 1, filename.string());
                    std::string num;
                    bool is_fp = false;

                    if (dit == '0')
                    {
                        try
                        {
                            if (it + 1 != code.end())
                            {
                                if (dit1 == 'x')
                                {
                                    it += 2;
                                    col += 2;

                                    do
                                    {
                                        if (isalpha(dit) && !(tolower(dit) == 'a' || tolower(dit) == 'b' || tolower(dit) == 'c' || tolower(dit) == 'd' || tolower(dit) == 'e' || tolower(dit) == 'f'))
                                        {
                                            Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Invalid syntax for a hexadecimal number", pos.file, pos.line, pos.start, col).log();
                                            exit(EXIT_FAILURE);
                                        }

                                        num.push_back(dit);
                                        incit;
                                    } while (isdigit(dit) || isalpha(dit));
                                    num = "0x" + bsc::toLower(num);
                                    DEBUG << "\nHexadecimal value: (" << num << ")\n";
                                    DEBUG << "Normal value: (" << std::to_string(std::stoul(bsc::toLower(num), nullptr, 16)) << ")\n";
                                }
                                else if (dit1 == 'b')
                                {
                                    it += 2;
                                    col += 2;

                                    do
                                    {
                                        if (dit != '0' && dit != '1')
                                        {
                                            Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Invalid syntax for a binary number", pos.file, pos.line, pos.start, col).log();
                                            exit(EXIT_FAILURE);
                                        }

                                        num.push_back(dit);
                                        incit;
                                    } while (isdigit(dit));
                                    num = "0b" + num;
                                    DEBUG << "\nBinary value: (" << num << ")\n";
                                    DEBUG << "Normal value: (" << std::to_string(std::stoul(bsc::split(num, 'b')[1], nullptr, 2)) << ")\n";
                                }
                                else if (dit1 == 'd')
                                {
                                    it += 2;
                                    col += 2;

                                    do
                                    {
                                        if (!isdigit(dit))
                                        {
                                            Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Invalid syntax for decimal number", pos.file, pos.line, pos.start, col).log();
                                            exit(EXIT_FAILURE);
                                        }

                                        num.push_back(dit);
                                        incit;

                                        // if (it + 1 == code.end())
                                        //     break;
                                    } while (isdigit(dit));
                                    num = "0d" + num;
                                    DEBUG << "\nDecimal value: (" << num << ")\n";
                                    DEBUG << "Normal value: (" << std::to_string(std::stoul(bsc::split(num, 'd')[1], nullptr, 10)) << ")\n";
                                }
                                else
                                {
                                    if (isalpha(dit1))
                                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::WARNING, "Unknown base with prefix: 0" + std::string(1, dit1), pos.file, pos.line, pos.start, col + 1).log();
                                }

                                if (!num.empty())
                                {
                                    pos.end = col - 1;
                                    res.push_back(Token(token_types::CONSTANT, num, "<CONSTANT>", pos));
                                    DEBUG << "Curchar: " << *it << std::endl;
                                    continue;
                                }
                            }
                        }
                        catch (std::out_of_range &e)
                        {
                            Exception(SYNTAX_EXCEPTION, Exception::ERR, "Numeric value too large to handle", this->filename.string(), line, col - num.size() - 1, col - 1).log();
                            exit(EXIT_FAILURE);
                        }
                    }

                    while (isdigit(dit) || dit == '.' || dit == '_')
                    {
                        if (dit == '.')
                        {
                            if ((it + 1) != code.end())
                            {
                                if (!isdigit(dit1))
                                {
                                    break;
                                }
                            }

                            if (is_fp)
                            {
                                Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "More than one dot is not allowed in a floating point value", filename.string(), line, col).log();
                                exit(EXIT_FAILURE);
                            }

                            is_fp = true;
                        }

                        // Skip if the current character is
                        // an underscore ('_')
                        // Because in Eliz, when lexing numbers
                        // underscores are just for better
                        // readability
                        if (dit == '_')
                        {
                            incit;
                            continue;
                        }

                        num += dit;
                        incit;
                    }

                    if (std::find_if(num.begin(), num.end(), [](auto c)
                                     { return isdigit(c); }) == num.end())
                    {
                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Invalid numeric literal", filename.string(), line, col, 1, "Expected at least one digit in the number").log();
                        exit(EXIT_FAILURE);
                    }

                    pos.end = col - 1;

                    // Add the number to the list of tokens
                    res.push_back(Token(token_types::CONSTANT, num, "<CONSTANT>", pos));

                    continue;
                }

                /* Identifier lexing */
                // Save everything until the current
                // character is not an English letter
                // or an underscore
                if (isalpha(dit) || dit == '_')
                {
                    std::string id;
                    uint64_t start = (line > 1 ? col - 1 : col);
                    uint64_t end = 1;

                    while (isalnum(dit) || dit == '_')
                    {
                        id += dit;
                        incit;
                    }

                    end = (line > 1 ? col - 1 : col);

                    if (isValidToken(id))
                    {
                        res.push_back(Token(token_types::KEYWORD, id, getTokenName(id), NodePos(line, start, end, filename.string())));
                    }
                    else
                        res.push_back(Token(token_types::IDENTIFIER, id, "<IDENTIFIER>", NodePos(line, start, end, filename.string())));

                    continue;
                }

                /* Operator and Symbol lexing */
                // Check if the current character is not
                // a whitespace, a line feed or a tab
                if (!bsc::isBlankChar(dit) && dit != '\n' && dit != '\t')
                {
                    // Check if the Token found is
                    // a valid eliz Token
                    // otherwise print an error
                    if (isValidToken(ctos(dit)))
                    {
                        std::string sym = ctos(dit);
                        uint64_t start = (line > 1 ? col - 1 : col);
                        while (isValidToken(sym + dit1))
                        {
                            sym += dit1;
                            incit;
                        }
                        uint64_t end = start + sym.size();
                        res.push_back(Token(getTokenType(sym), sym, getTokenName(sym), NodePos(line, start, end, filename.string())));
                    }
                    else
                    {
                        // Unexpected character found
                        Exception(ExceptionType::LEXICAL_EXCEPTION, Exception::ERR, "Unexpected character: '" + ctos(dit) + "'", filename.string(), line, col - 1).log();
                        exit(EXIT_FAILURE);
                    }
                }

                if (dit == '\n')
                {
                    line++;
                    col = 0;
                }
                incit;
            }

            // Append the EOF (End Of File) Token;
            // used to determine if we are at
            // the end of our Token stream
            res.push_back(Token(token_types::EOFILE, "<EOF>", "<EOF>", get_curr_pos()));

            // Write to the given Token stream
            output = res;

            return res;
        }
    };
}

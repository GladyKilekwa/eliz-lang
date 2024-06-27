#pragma once

#include <string>
#include <vector>
#include <map>
#include <optional>
#include <iterator>
#include <algorithm>
#include <cstdint>


#include "Eliz.h"
#include "Loc.h"
#include "Exception.h"

#include "basic.hpp"

namespace eliz
{
    enum TokenType
    {
        UndefinedToken = 0,
        Keyword,
        Operator,
        Symbol,
        Numeric,
        String,
        Identifier,
        Char,
        EOFile
    };

    static const std::map<TokenType, std::string>
        TOKEN_TYPE_TO_STRING{
            {Keyword, "KEYWORD"},
            {Operator, "OPERATOR"},
            {Symbol, "SYMBOL"},
            {Numeric, "NUMERIC"},
            {String, "STRING"},
            {Identifier, "IDENTIFIER"},
            {Char, "CHAR"},
            {EOFile, "EOF"}
        };

    static const bsc::triplet_map<std::string, std::string, TokenType>
        ElizTokens {
            /* Keywords */
            {"FUNCT", "funct", Keyword},
            {"RETURN", "return", Keyword},
            {"WHILE", "while", Keyword},
            {"FOR", "for", Keyword},
            {"IF", "if", Keyword},
            {"ELSE", "else", Keyword},
            {"VAR", "var", Keyword},
            {"CONST", "const", Keyword},
            {"SWITCH", "switch", Keyword},
            {"CASE", "case", Keyword},
            {"NULL", "null", Keyword},
            {"TRUE", "true", Keyword},
            {"FALSE", "false", Keyword},
            {"STRUCT", "struct", Keyword},
            {"GLOBAL", "global", Keyword},
            {"DO", "do", Keyword},
            {"ALIAS", "alias", Keyword},
            {"VARIADIC", "variadic", Keyword},
            {"IMPORT", "import", Keyword},
            {"CONTINUE", "continue", Keyword},
            {"BREAK", "break", Keyword},
            {"SIZEOF", "sizeof", Keyword},
            {"MODULE", "module", Keyword},
            {"TYPE", "type", Keyword},
            {"DEFER", "defer", Keyword},
            {"PUBLIC", "public", Keyword},
            {"PRIVATE", "private", Keyword},
            /* Arithmetic tokens */
            {"OR", "||", Operator},
            {"AND", "&&", Operator},
            {"EQ_EQ", "==", Operator},
            {"NOT_EQ", "!=", Operator},
            {"LOW_EQ", "<=", Operator},
            {"GRT_EQ", ">=", Operator},
            {"LOW", "<", Operator},
            {"GRT", ">", Operator},
            {"INCR", "++", Operator},
            {"DECR", "--", Operator},
            {"POW", "**", Operator},
            {"PLUS_EQ", "+=", Operator},
            {"MINUS_EQ", "-=", Operator},
            {"MUL_EQ", "*=", Operator},
            {"DIV_EQ", "/=", Operator},
            {"PLUS", "+", Operator},
            {"MINUS", "-", Operator},
            {"MUL", "*", Operator},
            {"DIV", "/", Operator},
            {"MOD", "%", Operator},
            {"EQ", "=", Operator},
            {"ARROW", "->", Operator},
            {"SCOPE", "::", Operator},
            {"BW_LSHIFT", "<<", Operator},
            {"BW_RSHIFT", ">>", Operator},
            {"BW_NOT", "~", Operator},
            {"BW_XOR", "^", Operator},
            {"BW_OR", "|", Operator},
            {"BW_AND", "&", Operator},
            /* Symbols */
            {"TYPE_SPEC", "@", Symbol},
            {"HASH", "#", Symbol},
            {"L_PAR", "(", Symbol},
            {"R_PAR", ")", Symbol}, 
            {"L_SBRA", "[", Symbol},
            {"R_SBRA", "]", Symbol}, 
            {"L_CBRA", "{", Symbol},
            {"R_CBRA", "}", Symbol},
            {"COMMA", ",", Symbol},
            {"DOT", ".", Symbol},
            {"DOLLAR", "$", Symbol},
            {"COLON", ":", Symbol},
            {"SEMICOLON", ";", Symbol},
            {"BANG", "!", Symbol},
            {"QUOTE", "'", Symbol},
            {"ELLIPSIS", "...",Symbol}
        };

    class Token
    {
    public:
        TokenType type_ {Operator};
        std::string name;
        std::string value;
        Loc pos;

        Token(TokenType token_type, std::string val, std::string name_, Loc pos_)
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
        for (auto i : ElizTokens)
        {
            if (i.second == s_)
                return true;
        }

        return false;
    }

    std::string getTokenName(std::string s_)
    {
        for (auto i : ElizTokens)
        {
            if (i.second == s_)
                return i.first;
        }
        return "<undefined>";
    }

    TokenType getTokenType(std::string s)
    {
        for (auto i : ElizTokens)
        {
            if (i.second == s)
                return i.third;
        }
        return TokenType::UndefinedToken;
    }

    class TokenStream : public std::vector<Token> {
    public:
        TokenStream(std::vector<Token>& stream_) {
            this->assign(stream_.begin(), stream_.end());
        }
        TokenStream() = default;
    };

    // The Tokenizer
    class Lexer {
    private:
        std::string _code;
        fs::path _filename;
        std::string::iterator _it;
        uint64_t _line = 1;
        uint64_t _col = 0;

    public:
        Lexer() {}

        bool isEOF(Token t) {
            return t.type_ == EOFile;
        }

        bool isEOF(TokenStream::iterator t) {
            return t->type_ == EOFile;
        }

        size_t getDistance(std::string s, std::string::iterator it) {
            return std::distance(s.begin(), it) + 1;
        }

        // Convert a character into a string
        std::string ctos(char c) {
            return std::string(1, c);
        }

private:
        auto curr() -> std::optional<char> {
            if (!at_end())
                return *_it;

            return std::nullopt;
        }

        auto next() -> std::optional<char> {
            if (!at_end(_it + 1))
                return *(_it + 1);

            return std::nullopt;
        }

        auto prev() -> std::optional<char> {
            if (_it == _code.begin())
                return std::nullopt;

            return *(_it - 1);
        }

        auto advance() -> void {
            if (!at_end()) {
                ++_it;
                ++_col;
            }
        }

        auto advance(int i) -> void {
            while (!at_end()) {
                if (i <= 0) break;

                ++_it;
                ++_col;

                --i;
            }
        }

        auto at_end() -> bool {
            return _it == _code.end();
        }

        auto at_end(std::string::iterator i) -> bool {
            return i == _code.end();
        }

public:

        std::optional<TokenStream> scan(
            std::string code,
            fs::path file
        )
        {
            _code = code;
            _filename = file;
            _it = _code.begin();
            _col = 0;
            _line = 1;

            TokenStream res;

            // Iterate through the code (std::string)
            // character by character with an std::string::iterator
            // to lex all the tokens
            while (!at_end())
            {
                // Skip the line if the two first characters are `//`
                if (curr().value_or(NULL) == '/' && next().value_or(NULL) == '/') {
                    while (curr().has_value()) {
                        if (curr().value() == '\n')
                            break;

                        advance();
                    }
                }

                /* String lexing */
                // Check if the character is a quote
                // then save every character in a variable
                // until it meets another quote
                if (curr().value_or(NULL) == '"')
                {
                    std::string str;
                    Loc pos (_filename, _line, _col, _line, _col);

                    advance();

                    while (curr().value_or(NULL) != '"')
                    {
                        // \"
                        if (curr().value_or(NULL) == '\\' && prev().value_or(NULL) != '\\' && next().value_or(NULL) == '"')
                            advance();

                        else if (curr().value_or(NULL) == '\n')
                        {
                            Exception(
                                ExceptionType::LexicalException,
                                ExceptionKind::Error,
                                "This is not a multiline string",
                                pos
                            ).log();
                            
                            return std::nullopt;
                        }

                        str += curr().value();
                        advance();

                        pos.line_end = _line;
                        pos.col_end = _col;
                    }

                    if (at_end()) {
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error, 
                            "Unterminated string", 
                            pos
                        ).log();
                        
                        return std::nullopt;
                    }

                    advance();

                    res.push_back(
                        Token(
                            TokenType::String,
                            str,
                            "<string>",
                            pos
                        )
                    );
                }

                /* Character lexing */
                if (curr().value_or(NULL) == '\'')
                {
                    Loc position (_filename, _line, _col, _line, _col);
                    std::string c;
                    
                    advance();

                    if (at_end())
                    {
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error,
                            "Unterminated character literal",
                            position
                        ).log();
                        
                        return std::nullopt;
                    }

                    c += curr().value();

                    if (curr().value() == '\\')
                    {
                        advance();
                        if (at_end())
                        {
                            Exception(
                                ExceptionType::LexicalException,
                                ExceptionKind::Error,
                                "Unterminated character literal",
                                position
                            ).log();
                            
                            return std::nullopt;
                        }
                        c += curr().value();
                    }
                    
                    advance();

                    if (at_end())
                    {
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error,
                            "Unterminated character literal",
                            position
                        ).log();

                        return std::nullopt;
                    }

                    if (curr().value() != '\'')
                    {
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error,
                            "Unexpected character `" + std::string(1, curr().value()) + "` while expecting a quote",
                            position
                        ).log();
                        return std::nullopt;
                    }

                    position.col_end = _col;
                    advance();
                    res.push_back(
                        Token(
                            TokenType::Char,
                            c,
                            "<char>",
                            position
                        )
                    );
                }

                /* Numeric literals lexing */
                // First, it checks if the current character
                // is a digit, if yes then it saves every
                // digit until the current character is not
                // a digit (except for separator like '_' and '.')
                if (isdigit(curr().value_or(NULL)))
                {
                    Loc pos(_filename, _line, _col, _line, _col);
                    std::string num;
                    bool is_fp = false;

                    if (curr().value() == '0')
                    {
                        try
                        {
                            if (next().has_value())
                            {
                                if (next().value() == 'x')
                                {
                                    advance(2);
                                    pos.col_end = _col;

                                    do
                                    {
                                        if (isalpha(curr().value()) && !(tolower(curr().value()) >= 'a' && tolower(curr().value()) <= 'f'))
                                        {
                                            Exception(
                                                ExceptionType::LexicalException,
                                                ExceptionKind::Error,
                                                "Invalid syntax for a hexadecimal number",
                                                pos
                                            ).log();
                                            return std::nullopt;
                                        }

                                        num.push_back(curr().value());
                                        advance();
                                        pos.col_end = _col;

                                    } while (isdigit(curr().value_or(NULL)) || isalpha(curr().value_or(NULL)));
                                    num = "0x" + bsc::toLower(num);
                                    DEBUG << "\nHexadecimal value: (" << num << ")\n";
                                    DEBUG << "Normal value: (" << std::to_string(std::stoul(bsc::toLower(num), nullptr, 16)) << ")\n";
                                }
                                else if (next().value() == 'b')
                                {
                                    advance(2);
                                    pos.col_end = _col;

                                    do
                                    {
                                        if (curr().value() != '0' && curr().value() != '1')
                                        {
                                            Exception(
                                                ExceptionType::LexicalException,
                                                ExceptionKind::Error,
                                                "Invalid syntax for a binary number",
                                                pos
                                            ).log();
                                            return std::nullopt;
                                        }

                                        num.push_back(curr().value());
                                        advance();
                                        pos.col_end = _col;

                                    } while (isdigit(curr().value_or(NULL)));
                                    num = "0b" + num;
                                    DEBUG << "\nBinary value: (" << num << ")\n";
                                    DEBUG << "Normal value: (" << std::to_string(std::stoul(bsc::split(num, 'b')[1], nullptr, 2)) << ")\n";
                                }
                                else if (next().value() == 'd')
                                {
                                    advance(2);
                                    pos.col_end = _col;

                                    do
                                    {
                                        if (!isdigit(curr().value()))
                                        {
                                            Exception(
                                                ExceptionType::LexicalException,
                                                ExceptionKind::Error,
                                                "Invalid syntax for decimal number",
                                                pos
                                            ).log();
                                            return std::nullopt;
                                        }

                                        num.push_back(curr().value());
                                        advance();
                                        pos.col_end = _col;

                                        // if (it + 1 == code.end())
                                        //     break;
                                    } while (isdigit(curr().value_or(NULL)));
                                    num = "0d" + num;
                                    DEBUG << "\nDecimal value: (" << num << ")\n";
                                    DEBUG << "Normal value: (" << std::to_string(std::stoul(bsc::split(num, 'd')[1], nullptr, 10)) << ")\n";
                                }
                                else
                                {
                                    if (isalpha(next().value()))
                                        Exception(
                                            ExceptionType::LexicalException,
                                            ExceptionKind::Warning,
                                            "Unknown base with prefix: 0" + std::string(1, next().value()),
                                            pos
                                        ).log();
                                }

                                if (!num.empty())
                                {
                                    pos.col_end = _col;
                                    res.push_back(
                                        Token(
                                            TokenType::Numeric,
                                            num, 
                                            "<numeric>",
                                            pos
                                        )
                                    );
                                    DEBUG << "Curchar: " << curr().value_or(' ') << std::endl;
                                    continue;
                                }
                            }
                        }
                        catch (std::out_of_range &e)
                        {
                            Exception(
                                ExceptionType::SyntaxException,
                                ExceptionKind::Error,
                                "Numeric value too large to handle",
                                pos
                            ).log();
                            return std::nullopt;
                        }
                    }

                    while (isdigit(curr().value_or(NULL)) || curr().value_or(NULL) == '.' || curr().value_or(NULL) == '_')
                    {
                        if (curr().value() == '.')
                        {
                            if (next().has_value())
                            {
                                if (!isdigit(next().value()))
                                    break;
                            }

                            if (is_fp)
                            {
                                Exception(
                                    ExceptionType::LexicalException,
                                    ExceptionKind::Error,
                                    "More than one dot is not allowed in a floating point value",
                                    Loc (_filename, _line, _col, _line, _col),
                                    "Remove this dot"
                                ).log();
                                return std::nullopt;
                            }

                            is_fp = true;
                        }

                        // Skip if the current character is
                        // an underscore ('_')
                        // Because in Eliz, when lexing numbers
                        // underscores are just for better
                        // readability
                        if (curr().value_or(NULL) == '_') {
                            advance();
                            continue;
                        }

                        num += curr().value();
                        advance();
                    }

                    if (std::find_if(num.begin(), num.end(), [](auto c)
                                     { return isdigit(c); }) == num.end())
                    {
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error,
                            "Invalid numeric literal",
                            pos,
                            "Expected at least one digit in the number"
                        ).log();
                        return std::nullopt;
                    }

                    pos.col_end = _col;

                    // Add the number to the list of tokens
                    res.push_back(
                        Token(
                            TokenType::Numeric,
                            num,
                            "<numeric>",
                            pos
                        )
                    );

                    continue;
                }

                /* Identifier and Keyword lexing */
                // Save everything until the current
                // character is not an English letter
                // or an underscore
                if (isalpha(curr().value_or(NULL)) || curr().value_or(NULL) == '_')
                {
                    std::string id;
                    Loc pos (_filename, _line, _col, _line, _col);

                    while (isalnum(curr().value()) || curr().value() == '_') {
                        id += curr().value();
                        advance();
                    }

                    pos.col_end = _col;

                    if (isValidToken(id)) {
                        res.push_back(
                            Token(
                                TokenType::Keyword,
                                id,
                                getTokenName(id),
                                pos
                            )
                        );
                    }
                    else
                        res.push_back(
                            Token(
                                TokenType::Identifier,
                                id,
                                "<identifier>",
                                pos
                            )
                        );

                    continue;
                }

                /* Operator and Symbol lexing */
                // Check if the current character is not
                // a whitespace, a line feed or a tab
                if (!bsc::isBlankChar(curr().value_or(NULL)) && curr().value_or(NULL) != '\n' && curr().value_or(NULL) != '\t')
                {
                    // Check if the Token found is a valid eliz Token
                    // otherwise print an error
                    if (isValidToken(std::string(1, curr().value())))
                    {
                        std::string sym = std::string(1, curr().value());
                        Loc pos (_filename, _line, _col, _line, _col);

                        while (isValidToken(sym + next().value_or(' ')))
                        {
                            sym += next().value();
                            advance();
                        }

                        pos.col_end = _col;
                        res.push_back(
                            Token(
                                getTokenType(sym),
                                sym,
                                getTokenName(sym),
                                pos
                            )
                        );
                    }
                    else
                    {
                        // Unexpected character found
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error,
                            "Unexpected character: '" + std::string(1, curr().value()) + "'",
                            Loc (_filename, _line, _col, _line, _col)
                        ).log();

                        return std::nullopt;
                    }
                }

                if (curr().value_or(NULL) == '\n') {
                    _line++;
                    _col = 0;
                }
                
                advance();
            }

            // Append the EOF (End Of File) Token;
            // used to determine if we are at
            // the end of our Token stream
            res.push_back(
                Token(
                    TokenType::EOFile,
                    "<EOF>",
                    "<EOF>",
                    Loc(_filename, _line, _col, _line, _col)
                )
            );

            return res;
        }
    };
}
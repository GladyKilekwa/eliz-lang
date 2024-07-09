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

        static bool is_eof(Token t) {
            return t.type_ == EOFile;
        }

        static bool is_eof(TokenStream::iterator t) {
            return t->type_ == EOFile;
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
            // eliz::debug("[Lexer.h] Lexer::scan(): [1]");
            _code = code;
            _filename = file;
            _it = _code.begin();
            _col = 0;
            _line = 1;

            TokenStream res;

            // eliz::debug("[Lexer.h] Lexer::scan(): [2]");

            // Iterate through the code (std::string)
            // character by character with an std::string::iterator
            // to lex all the tokens
            while (!at_end())
            {
                // Skip the line if the two first characters are `//`
                if (curr().value_or(NULL) == '/' && next().value_or(NULL) == '/') {
                    // eliz::debug("[Lexer.h] Lexer::scan(): [3]");

                    while (curr().has_value()) {
                        if (curr().value() == '\n')
                            break;

                        advance();
                    }

                    // eliz::debug("[Lexer.h] Lexer::scan(): [4]");
                }

                /* String lexing */
                // Check if the character is a quote
                // then save every character in a variable
                // until it meets another quote
                if (curr().value_or(NULL) == '"')
                {
                    // eliz::debug("[Lexer.h] Lexer::scan(): [5]");
                    std::string str;
                    Loc pos (_filename, _line, _col, _line, _col);

                    advance();

                    // eliz::debug("[Lexer.h] Lexer::scan(): [6]");

                    while (curr().value_or(NULL) != '"')
                    {
                        // eliz::debug("[Lexer.h] Lexer::scan(): [7]");
                        // \"
                        if (curr().value_or(NULL) == '\\' && prev().value_or(NULL) != '\\' && next().value_or(NULL) == '"') {
                            advance();
                            // eliz::debug("[Lexer.h] Lexer::scan(): [8]");
                        }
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

                    // eliz::debug("[Lexer.h] Lexer::scan(): [9]");

                        str += curr().value();
                        advance();

                        pos.line_end = _line;
                        pos.col_end = _col;
                    }

                    // eliz::debug("[Lexer.h] Lexer::scan(): [10]");


                    if (at_end()) {
                        Exception(
                            ExceptionType::LexicalException,
                            ExceptionKind::Error, 
                            "Unterminated string", 
                            pos
                        ).log();
                        
                        return std::nullopt;
                    }

                    // eliz::debug("[Lexer.h] Lexer::scan(): [11]");


                    advance();

                    res.push_back(
                        Token(
                            TokenType::String,
                            str,
                            "<string>",
                            pos
                        )
                    );

                    // eliz::debug("[Lexer.h] Lexer::scan(): [12]");

                }

                /* Character lexing */
                if (curr().value_or(NULL) == '\'')
                {
                    // eliz::debug("[Lexer.h] Lexer::scan(): [13]");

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

                    // eliz::debug("[Lexer.h] Lexer::scan(): [14]");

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

                        // eliz::debug("[Lexer.h] Lexer::scan(): [15]");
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

                    // eliz::debug("[Lexer.h] Lexer::scan(): [16]");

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

                    // eliz::debug("[Lexer.h] Lexer::scan(): [17]");
                }

                /* Numeric literals lexing */
                // First, it checks if the current character
                // is a digit, if yes then it saves every
                // digit until the current character is not
                // a digit (except for separator like '_' and '.')
                if (isdigit(curr().value_or(NULL)))
                {
                    // eliz::debug("[Lexer.h] Lexer::scan(): [18]");

                    Loc pos(_filename, _line, _col, _line, _col);
                    std::string num;
                    bool is_fp = false;

                    if (curr().value() == '0')
                    {
                        try
                        {
                            if (next().has_value())
                            {
                                // eliz::debug("[Lexer.h] Lexer::scan(): [19]");

                                if (next().value() == 'x')
                                {
                                    advance(2);
                                    pos.col_end = _col;

                                    do
                                    {
                                        // eliz::debug("[Lexer.h] Lexer::scan(): [20]");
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
                                    // eliz::debug("[Lexer.h] Lexer::scan(): [21]");
                                }
                                else if (next().value() == 'b')
                                {
                                    // eliz::debug("[Lexer.h] Lexer::scan(): [22]");
                                    advance(2);
                                    pos.col_end = _col;

                                    do
                                    {
                                        // eliz::debug("[Lexer.h] Lexer::scan(): [23]");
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
                                    // eliz::debug("[Lexer.h] Lexer::scan(): [24]");
                                }
                                else if (next().value() == 'd')
                                {
                                    // eliz::debug("[Lexer.h] Lexer::scan(): [25]");

                                    advance(2);
                                    pos.col_end = _col;

                                    do
                                    {
                                        // eliz::debug("[Lexer.h] Lexer::scan(): [26]");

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

                                    // eliz::debug("[Lexer.h] Lexer::scan(): [27]");

                                }
                                else
                                {
                                    // eliz::debug("[Lexer.h] Lexer::scan(): [28]");

                                    if (isalpha(next().value()))
                                        Exception(
                                            ExceptionType::LexicalException,
                                            ExceptionKind::Warning,
                                            "Unknown base with prefix: 0" + std::string(1, next().value()),
                                            pos
                                        ).log();
                                }

                                // eliz::debug("[Lexer.h] Lexer::scan(): [29]");


                                if (!num.empty())
                                {
                                    // eliz::debug("[Lexer.h] Lexer::scan(): [30]");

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

                    // eliz::debug("[Lexer.h] Lexer::scan(): [31]");


                    while (isdigit(curr().value_or(NULL)) || curr().value_or(NULL) == '.' || curr().value_or(NULL) == '_')
                    {
                        // eliz::debug("[Lexer.h] Lexer::scan(): [32]");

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

                    // eliz::debug("[Lexer.h] Lexer::scan(): [33]");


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
                    // eliz::debug("[Lexer.h] Lexer::scan(): [33]");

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
                    // eliz::debug("[Lexer.h] Lexer::scan(): [34]");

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
                // eliz::debug("[Lexer.h] Lexer::scan(): [35]");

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

            // eliz::debug("[Lexer.h] Lexer::scan(): [36]");


            return std::optional<TokenStream> {res};
        }
    };
}
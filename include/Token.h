#pragma once

#include <map>
#include <string>

#include "Eliz.h"
#include "Loc.h"

namespace eliz {

    enum TokenType {
        Undefined = 0,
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
        TokenTypeStr {
            {Undefined, "UNDEFINED"},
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
            {"LOCAL", "local", Keyword},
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
            // {"POW", "**", Operator},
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

    class Token {
    public:
        TokenType type_ {Operator};
        std::string name;
        std::string value;
        Loc pos;

        Token(TokenType token_type, std::string val, std::string name_, Loc pos_ = Loc()) {
            type_ = token_type;
            value = val;
            name = name_;
            pos = pos_;
        }

        Token() = default;

        bool operator==(const Token t) {
            return (
                this->name == t.name &&
                this->type_ == t.type_ &&
                this->value == t.value);
        }
    };

    bool isValidToken(std::string s_) {
        for (auto i : ElizTokens) {
            if (i.second == s_)
                return true;
        }

        return false;
    }

    std::string getTokenName(std::string s_) {
        for (auto i : ElizTokens) {
            if (i.second == s_)
                return i.first;
        }
        return "<undefined>";
    }

    TokenType getTokenType(std::string s) {
        for (auto i : ElizTokens) {
            if (i.second == s)
                return i.third;
        }
        return TokenType::Undefined;
    }

    class TokenStream : public std::vector<Token> {
    public:
        TokenStream(std::vector<Token>& stream_) {
            this->assign(stream_.begin(), stream_.end());
        }
        TokenStream() {}
    };
    
} // namespace eliz

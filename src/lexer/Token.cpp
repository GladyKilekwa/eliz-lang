#include "lexer/Token.h"

#include <charconv>
#include <string>
#include <system_error>

namespace eliz {
std::string_view spelling(TokenKind kind) {
        switch (kind) {
            case TokenKind::Plus: return "+";
            case TokenKind::Minus: return "-";
            case TokenKind::Star: return "*";
            case TokenKind::Slash: return "/";
            case TokenKind::Percent: return "%";
            case TokenKind::Amp: return "&";
            case TokenKind::Pipe: return "|";
            case TokenKind::Question: return "?";
            case TokenKind::Caret: return "^";
            case TokenKind::Tilde: return "~";
            case TokenKind::Bang: return "!";
            case TokenKind::LtLt: return "<<";
            case TokenKind::GtGt: return ">>";
            case TokenKind::EqEq: return "==";
            case TokenKind::BangEq: return "!=";
            case TokenKind::Lt: return "<";
            case TokenKind::LtEq: return "<=";
            case TokenKind::Gt: return ">";
            case TokenKind::GtEq: return ">=";
            case TokenKind::AmpAmp: return "&&";
            case TokenKind::PipePipe: return "||";
            case TokenKind::Eq: return "=";
            case TokenKind::PlusEq: return "+=";
            case TokenKind::MinusEq: return "-=";
            case TokenKind::StarEq: return "*=";
            case TokenKind::SlashEq: return "/=";
            case TokenKind::PercentEq: return "%=";
            case TokenKind::AmpEq: return "&=";
            case TokenKind::PipeEq: return "|=";
            case TokenKind::CaretEq: return "^=";
            case TokenKind::LtLtEq: return "<<=";
            case TokenKind::GtGtEq: return ">>=";
            default: return to_string(kind);
        }
    }

    std::string_view to_string(TokenKind kind) {
        switch (kind) {
            case TokenKind::Identifier: return "Identifier";
            case TokenKind::Integer: return "Integer";
            case TokenKind::Float: return "Float";
            case TokenKind::String: return "String";
            case TokenKind::FString: return "FString";
            case TokenKind::Char: return "Char";
            case TokenKind::Module: return "Module";
            case TokenKind::Import: return "Import";
            case TokenKind::Alias: return "Alias";
            case TokenKind::Struct: return "Struct";
            case TokenKind::Extend: return "Extend";
            case TokenKind::Interface: return "Interface";
            case TokenKind::Pub: return "Pub";
            case TokenKind::As: return "As";
            case TokenKind::Global: return "Global";
            case TokenKind::Var: return "Var";
            case TokenKind::Const: return "Const";
            case TokenKind::Funct: return "Funct";
            case TokenKind::Return: return "Return";
            case TokenKind::If: return "If";
            case TokenKind::Else: return "Else";
            case TokenKind::While: return "While";
            case TokenKind::Break: return "Break";
            case TokenKind::Continue: return "Continue";
            case TokenKind::Defer: return "Defer";
            case TokenKind::For: return "For";
            case TokenKind::Switch: return "Switch";
            case TokenKind::Case: return "Case";
            case TokenKind::Enum: return "Enum";
            case TokenKind::In: return "In";
            case TokenKind::Sizeof: return "Sizeof";
            case TokenKind::True: return "True";
            case TokenKind::False: return "False";
            case TokenKind::Null: return "Null";
            case TokenKind::LParen: return "LParen";
            case TokenKind::RParen: return "RParen";
            case TokenKind::LBrace: return "LBrace";
            case TokenKind::RBrace: return "RBrace";
            case TokenKind::LBracket: return "LBracket";
            case TokenKind::RBracket: return "RBracket";
            case TokenKind::Comma: return "Comma";
            case TokenKind::Colon: return "Colon";
            case TokenKind::ColonColon: return "ColonColon";
            case TokenKind::Semicolon: return "Semicolon";
            case TokenKind::Dot: return "Dot";
            case TokenKind::Ellipsis: return "Ellipsis";
            case TokenKind::DotDot: return "DotDot";
            case TokenKind::DotDotEq: return "DotDotEq";
            case TokenKind::At: return "At";
            case TokenKind::Hash: return "Hash";
            case TokenKind::Amp: return "Amp";
            case TokenKind::Star: return "Star";
            case TokenKind::Plus: return "Plus";
            case TokenKind::Minus: return "Minus";
            case TokenKind::Slash: return "Slash";
            case TokenKind::Percent: return "Percent";
            case TokenKind::Caret: return "Caret";
            case TokenKind::Pipe: return "Pipe";
            case TokenKind::Question: return "Question";
            case TokenKind::Is: return "Is";
            case TokenKind::Fails: return "Fails";
            case TokenKind::Fail: return "Fail";
            case TokenKind::Try: return "Try";
            case TokenKind::Bang: return "Bang";
            case TokenKind::Tilde: return "Tilde";
            case TokenKind::Eq: return "Eq";
            case TokenKind::EqEq: return "EqEq";
            case TokenKind::BangEq: return "BangEq";
            case TokenKind::Lt: return "Lt";
            case TokenKind::LtEq: return "LtEq";
            case TokenKind::Gt: return "Gt";
            case TokenKind::GtEq: return "GtEq";
            case TokenKind::AmpAmp: return "AmpAmp";
            case TokenKind::PipePipe: return "PipePipe";
            case TokenKind::LtLt: return "LtLt";
            case TokenKind::GtGt: return "GtGt";
            case TokenKind::PlusEq: return "PlusEq";
            case TokenKind::MinusEq: return "MinusEq";
            case TokenKind::StarEq: return "StarEq";
            case TokenKind::SlashEq: return "SlashEq";
            case TokenKind::PercentEq: return "PercentEq";
            case TokenKind::AmpEq: return "AmpEq";
            case TokenKind::PipeEq: return "PipeEq";
            case TokenKind::CaretEq: return "CaretEq";
            case TokenKind::LtLtEq: return "LtLtEq";
            case TokenKind::GtGtEq: return "GtGtEq";
            case TokenKind::EndOfFile: return "EndOfFile";
            case TokenKind::Error: return "Error";
        }
        return "?";
    }

    std::optional<std::uint64_t> integer_value(std::string_view text) {
        int base = 10;
        if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'b' || text[1] == 'd')) {
            base = text[1] == 'x' ? 16 : text[1] == 'b' ? 2 : 10;
            text.remove_prefix(2);
        }

        std::string digits;
        for (char c : text) {
            if (c != '_') digits += c;
        }

        std::uint64_t value = 0;
        const char *end = digits.data() + digits.size();
        auto [stopped_at, error] = std::from_chars(digits.data(), end, value, base);
        if (error != std::errc{} || stopped_at != end) return std::nullopt;
        return value;
    }

    namespace {
        // what \n, \t and the others stand for; the lexer already rejected any other escape
        char escaped_char(char letter) {
            switch (letter) {
                case 'n': return '\n';
                case 't': return '\t';
                case 'r': return '\r';
                case '0': return '\0';
                default: return letter; // \\ \' \"
            }
        }
    } // namespace

    std::uint32_t char_value(std::string_view text) {
        const std::string_view inside = text.substr(1, text.size() - 2);
        if (inside.size() == 2 && inside[0] == '\\') return static_cast<unsigned char>(escaped_char(inside[1]));

        // UTF-8: the first byte says how many follow, and each one after it adds 6 bits
        const auto first = static_cast<unsigned char>(inside[0]);
        if (first < 0x80) return first;
        std::uint32_t value = 0;
        std::size_t following = 0;
        if ((first >> 5) == 0b110) {
            value = first & 0x1F;
            following = 1;
        } else if ((first >> 4) == 0b1110) {
            value = first & 0x0F;
            following = 2;
        } else {
            value = first & 0x07;
            following = 3;
        }
        for (std::size_t i = 1; i <= following && i < inside.size(); ++i)
            value = (value << 6) | (static_cast<unsigned char>(inside[i]) & 0x3F);
        return value;
    }

    std::string string_value(std::string_view text) {
        return unescape(text.substr(1, text.size() - 2));
    }

    std::string unescape(std::string_view inside) {
        std::string bytes;
        for (std::size_t i = 0; i < inside.size(); ++i) {
            if (inside[i] == '\\' && i + 1 < inside.size()) {
                bytes += escaped_char(inside[++i]);
                continue;
            }
            bytes += inside[i];
        }
        return bytes;
    }
} // namespace eliz

#include "lexer/Token.h"

#include <charconv>
#include <string>
#include <system_error>

namespace eliz {
    std::string_view to_string(TokenKind kind) {
        switch (kind) {
            case TokenKind::Identifier: return "Identifier";
            case TokenKind::Integer: return "Integer";
            case TokenKind::Float: return "Float";
            case TokenKind::String: return "String";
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
} // namespace eliz

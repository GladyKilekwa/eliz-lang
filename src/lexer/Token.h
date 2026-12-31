#pragma once

#include "support/Diagnostic.h"
#include <cstdint>
#include <optional>
#include <string_view>
namespace eliz {
    enum class TokenKind : unsigned char {
        // literals
        Identifier,
        Integer,
        Float,
        String,
        FString, // f"x is {x}"
        Char,
        // keywords
        Module,
        Import,
        Alias,
        Struct,
        Enum,
        Extend,
        Interface,
        Pub,
        As,
        Global,
        Var,
        Const,
        Funct,
        Return,
        If,
        Else,
        While,
        For,
        In,
        Switch,
        Case,
        Is,
        Fails,
        Fail,
        Try,
        Break,
        Continue,
        Defer,
        Sizeof,
        True,
        False,
        Null,

        // punctuation and operators
        LParen,
        RParen,
        LBrace,
        RBrace,
        LBracket,
        RBracket,

        Comma,
        Colon,
        ColonColon,
        Semicolon,
        Dot,
        Ellipsis,
        Question, // the ? of @?i32
        DotDot,   // 0..10
        DotDotEq, // 0..=10
        At,
        Hash,
        Amp,
        Star,

        Plus,
        Minus,
        Slash,
        Percent,
        Caret,
        Pipe,
        Bang,
        Tilde,

        Eq,
        EqEq,
        BangEq,
        Lt,
        LtEq,
        Gt,
        GtEq,
        AmpAmp,
        PipePipe,
        LtLt,
        GtGt,

        PlusEq,
        MinusEq,
        StarEq,
        SlashEq,
        PercentEq,
        AmpEq,
        PipeEq,
        CaretEq,
        LtLtEq,
        GtGtEq,

        // special
        EndOfFile,
        Error,
    };

    std::string_view to_string(TokenKind kind);
    std::string_view spelling(TokenKind kind); // as it's written, "+" for Plus; to_string's name for the rest

    // An Integer token's value: "1_000", "0xFF", "0b1010", "0d99". Nullopt if it doesn't fit in 64 bits.
    std::optional<std::uint64_t> integer_value(std::string_view text);

    // A Char token's code point: 'a', '\n', 'é'. The text keeps its quotes.
    std::uint32_t char_value(std::string_view text);

    // A String token's bytes, with its quotes gone and escapes such as \n turned into the real thing
    std::string string_value(std::string_view text);

    // Text as written between quotes, with escapes such as \n turned into the real thing
    std::string unescape(std::string_view inside);

    struct Token {
        TokenKind kind;
        std::string_view text; // slice from the source: no copy
        SourceLocation location;
        bool newline_before = false;
    };
} // namespace eliz
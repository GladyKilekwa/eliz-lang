#pragma once

#include "support/Diagnostic.h"
#include <string_view>
namespace eliz {
    enum class TokenKind : unsigned char {
        // literals
        Identifier,
        Integer,
        Float,
        String,
        Char,
        // keywords
        Module,
        Import,
        Alias,
        Struct,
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

        // special
        EndOfFile,
        Error,
    };

    std::string_view to_string(TokenKind kind);

    struct Token {
        TokenKind kind;
        std::string_view text; // slice from the source: no copy
        SourceLocation location;
        bool newline_before = false;
    };
} // namespace eliz
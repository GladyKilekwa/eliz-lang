#pragma once

#include "lexer/Token.h"
#include "support/Diagnostic.h"
#include <string_view>
#include <vector>

namespace eliz {
    class Lexer {
    public:
        Lexer(std::string_view source, std::string_view file, Diagnostics &diags);
        // for text that starts partway into a file, such as the x in f"{x}"
        Lexer(std::string_view source, SourceLocation start, Diagnostics &diags);
        std::vector<Token> tokenise(); // always ends with EndOfFile

    private:
        std::string_view source_;
        std::string_view file_;
        Diagnostics &diags_;

        std::size_t pos_ = 0;    // index of the next character to read
        std::uint32_t line_ = 1; // 1-based, like SourceLocation
        std::uint32_t column_ = 1;
    };
} // namespace eliz
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace eliz::format {
    // The text in Eliz's one style: indented 4 spaces a level, one space around operators, at most
    // one blank line in a row. Only whitespace changes, and the line breaks stay where they are.
    // Nullopt when the text doesn't lex, or when formatting would change its tokens.
    std::optional<std::string> format_source(std::string_view text);
} // namespace eliz::format

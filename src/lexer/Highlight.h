#pragma once

#include <string>
#include <string_view>

namespace eliz {
    // One line of Eliz with terminal colours, for the code shown in errors. Works line by line
    // because nothing in Eliz spans lines: strings stop at a newline and comments are //.
    std::string highlight_line(std::string_view line);
} // namespace eliz

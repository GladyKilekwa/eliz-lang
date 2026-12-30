#pragma once

#include "support/Diagnostic.h"
#include <string>
#include <string_view>

namespace eliz {
    // The framed block for one diagnostic, with colour codes. source is the text of the file it
    // points at, or empty to show only the header. highlighter colours the code lines, if set.
    std::string render(const Diagnostic &diagnostic, std::string_view source, const Highlighter &highlighter = {});
} // namespace eliz

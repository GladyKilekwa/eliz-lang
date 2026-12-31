#pragma once

#include "support/Diagnostic.h"
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace eliz::lsp {
    // file:///Users/kim/a%20b.elz <-> /Users/kim/a b.elz
    std::filesystem::path path_of(std::string_view uri);
    std::string uri_of(const std::filesystem::path &path);

    // Editors count lines from 0 and columns in UTF-16 code units; the compiler counts both from
    // 1, and columns in bytes. text is the whole file the place is in.
    nlohmann::json range_of(const SourceLocation &location, std::string_view text);

    // From the start of the text to its end
    nlohmann::json whole_range(std::string_view text);

    // The other way: the byte offset of an editor's {line, character}, kept inside the text
    std::size_t offset_of(std::string_view text, const nlohmann::json &position);
} // namespace eliz::lsp

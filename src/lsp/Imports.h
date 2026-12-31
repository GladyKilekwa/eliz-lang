#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace eliz::lsp {
    // An import line as it's written. Read from the text, not the parsed file: code being typed
    // often doesn't parse, and completion is wanted most then.
    struct WrittenImport {
        std::string path;  // esl/string
        std::string alias; // out in: import "esl/io" as out
    };

    std::vector<WrittenImport> written_imports(std::string_view text);

    // The edit that adds import "path": after the last import, else after the module line, else
    // after the comments the file starts with
    nlohmann::json import_edit(std::string_view text, std::string_view path);
} // namespace eliz::lsp

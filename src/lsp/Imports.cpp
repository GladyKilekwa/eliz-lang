#include "lsp/Imports.h"
#include <format>

namespace eliz::lsp {
    namespace {
        std::string_view without_indent(std::string_view line) {
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
            return line;
        }

        std::vector<std::string_view> lines_of(std::string_view text) {
            std::vector<std::string_view> lines;
            std::size_t start = 0;
            while (start <= text.size()) {
                const std::size_t end = std::min(text.find('\n', start), text.size());
                lines.push_back(text.substr(start, end - start));
                start = end + 1;
            }
            return lines;
        }

        nlohmann::json insert_at(int line, std::string text) {
            const nlohmann::json at = {{"line", line}, {"character", 0}};
            return {{"range", {{"start", at}, {"end", at}}}, {"newText", std::move(text)}};
        }
    } // namespace

    std::vector<WrittenImport> written_imports(std::string_view text) {
        std::vector<WrittenImport> imports;
        for (std::string_view line : lines_of(text)) {
            line = without_indent(line);
            if (!line.starts_with("import ")) continue;
            const auto open = line.find('"');
            const auto close = open == std::string_view::npos ? open : line.find('"', open + 1);
            if (close == std::string_view::npos) continue;
            WrittenImport import{.path = std::string(line.substr(open + 1, close - open - 1))};
            std::string_view rest = without_indent(line.substr(close + 1));
            if (rest.starts_with("as ")) {
                rest = without_indent(rest.substr(3));
                std::size_t end = 0;
                while (end < rest.size() && (std::isalnum(static_cast<unsigned char>(rest[end])) || rest[end] == '_')) ++end;
                import.alias = std::string(rest.substr(0, end));
            }
            imports.push_back(std::move(import));
        }
        return imports;
    }

    nlohmann::json import_edit(std::string_view text, std::string_view path) {
        const auto lines = lines_of(text);
        const std::string import = std::format("import \"{}\"\n", path);

        int last_import = -1;
        int module_line = -1;
        for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
            const std::string_view line = without_indent(lines[i]);
            if (line.starts_with("import ")) last_import = i;
            if (line.starts_with("module ")) module_line = i;
        }
        if (last_import >= 0) return insert_at(last_import + 1, import);
        if (module_line >= 0) return insert_at(module_line + 1, "\n" + import);

        // past the comments and #(...) at the top, which say what the file is
        int first_code = 0;
        while (first_code < static_cast<int>(lines.size())) {
            const std::string_view line = without_indent(lines[first_code]);
            if (!line.empty() && !line.starts_with("//") && !line.starts_with("#(")) break;
            ++first_code;
        }
        if (first_code == static_cast<int>(lines.size())) first_code = 0;
        // a blank line apart from the code, and from a comment above it
        int at = first_code;
        while (at > 0 && without_indent(lines[at - 1]).empty()) --at;
        const bool after_comment = at > 0;
        return insert_at(at, (after_comment ? "\n" : "") + import + (after_comment ? "" : "\n"));
    }
} // namespace eliz::lsp

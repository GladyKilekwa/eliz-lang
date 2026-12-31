#include "lsp/Modules.h"
#include "lexer/Lexer.h"
#include "parser/Parser.h"
#include "support/Diagnostic.h"
#include "support/File.h"
#include "support/String.h"

namespace eliz::lsp {
    namespace fs = std::filesystem;

    namespace {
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

        std::string_view trimmed(std::string_view line) {
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
            while (!line.empty() && (line.back() == ' ' || line.back() == '\r' || line.back() == '{')) line.remove_suffix(1);
            return line;
        }

        // The declaration's first line as it's written, without pub, its body or its value:
        // "pub funct join(pieces @[]str, between @str) @str {" is "join(pieces @[]str, between @str) @str"
        std::string signature_of(std::string_view line, std::string_view keyword) {
            line = trimmed(line);
            if (line.starts_with("pub ")) line.remove_prefix(4);
            if (line.starts_with(keyword)) line.remove_prefix(keyword.size());
            line = trimmed(line);
            if (const auto body = line.find(" = "); body != std::string_view::npos && keyword == "funct ") line = line.substr(0, body);
            return std::string(trimmed(line));
        }

        std::string doc_above(const std::vector<std::string_view> &lines, std::uint32_t line) {
            std::vector<std::string_view> comments;
            for (std::size_t at = line - 1; at-- > 0;) {
                const std::string_view text = trimmed(lines[at]);
                if (!text.starts_with("//")) break;
                comments.insert(comments.begin(), trimmed(text.substr(2)));
            }
            std::string doc;
            for (const auto comment : comments) doc += (doc.empty() ? "" : " ") + std::string(comment);
            return doc;
        }

        std::optional<Importable> importable_of(const ast::Decl &decl, const std::vector<std::string_view> &lines) {
            if (!decl.is_pub || decl.name.empty() || decl.location.line == 0 || decl.location.line > lines.size()) return std::nullopt;
            using Kind = Importable::Kind;
            Kind kind = Kind::Function;
            std::string_view keyword;
            switch (decl.kind) {
                case ast::Decl::Kind::Function: kind = Kind::Function, keyword = "funct "; break;
                case ast::Decl::Kind::Struct: kind = Kind::Struct, keyword = "struct "; break;
                case ast::Decl::Kind::Enum: kind = Kind::Enum, keyword = "enum "; break;
                case ast::Decl::Kind::Interface: kind = Kind::Interface, keyword = "interface "; break;
                case ast::Decl::Kind::Alias: kind = Kind::Alias, keyword = "alias "; break;
                case ast::Decl::Kind::Var: kind = Kind::Constant; break;
                case ast::Decl::Kind::Extend: return std::nullopt; // its methods go with the type
            }
            const std::string_view line = lines[decl.location.line - 1];
            std::string signature = keyword.empty() ? std::string(trimmed(line)) : signature_of(line, keyword);
            if (signature.starts_with("pub ")) signature.erase(0, 4);
            return Importable{.name = std::string(decl.name), .kind = kind, .signature = std::move(signature),
                              .doc = doc_above(lines, decl.location.line)};
        }

        std::string without_extension(const fs::path &relative) {
            fs::path path = relative;
            path.replace_extension();
            return path.generic_string();
        }
    } // namespace

    const Module *ModuleIndex::read(const fs::path &file, std::string import_path) {
        std::error_code error;
        const auto changed = fs::last_write_time(file, error);
        if (error) return nullptr;
        auto &cached = cache_[file];
        if (!cached.read || cached.changed != changed) {
            cached.read = true;
            cached.changed = changed;
            cached.module.reset();

            const std::string text = read_file(file);
            Diagnostics ignored; // a file being edited has mistakes; whatever parsed is still useful
            const std::string name = file.string();
            Lexer lexer(text, name, ignored);
            const auto tokens = lexer.tokenise();
            Parser parser(tokens, ignored);
            const ast::File ast = parser.parse_file();
            ignored.clear();

            if (!ast.module_name.empty()) {
                Module module{.file = file, .name = std::string(ast.module_name)};
                const auto lines = lines_of(text);
                for (const auto &decl : ast.decls)
                    if (auto found = importable_of(*decl, lines)) module.names.push_back(std::move(*found));
                cached.module = std::move(module);
            }
        }
        if (!cached.module) return nullptr;
        cached.module->import_path = std::move(import_path); // nearby paths depend on who's asking
        return &*cached.module;
    }

    std::vector<const Module *> ModuleIndex::modules_for(const fs::path &file, const std::vector<fs::path> &library_folders) {
        std::vector<const Module *> modules;
        std::error_code ignored;
        const auto add = [&](const fs::path &found, std::string import_path) {
            if (found.extension() != ".elz" || fs::equivalent(found, file, ignored)) return;
            if (const Module *module = read(found, std::move(import_path))) modules.push_back(module);
        };

        for (const auto &folder : library_folders) {
            for (const auto &entry : fs::recursive_directory_iterator(folder, ignored)) {
                const fs::path relative = entry.path().lexically_relative(folder);
                if (relative == fs::path("esl") / "prelude.elz") continue; // already in every file
                add(entry.path(), without_extension(relative));
            }
        }

        // next to the file, and one folder down: ./geometry and ./shapes/circle
        const fs::path here = file.parent_path();
        for (const auto &entry : fs::directory_iterator(here, ignored)) {
            if (entry.is_directory(ignored)) {
                for (const auto &inner : fs::directory_iterator(entry.path(), ignored))
                    add(inner.path(), "./" + without_extension(inner.path().lexically_relative(here)));
            } else {
                add(entry.path(), "./" + without_extension(entry.path().lexically_relative(here)));
            }
        }
        return modules;
    }

    std::vector<std::string> ModuleIndex::prelude_names(const std::vector<fs::path> &library_folders) {
        for (const auto &folder : library_folders) {
            const fs::path prelude = folder / "esl" / "prelude.elz";
            if (!fs::is_regular_file(prelude)) continue;
            std::vector<std::string> names;
            if (const Module *module = read(prelude, "esl/prelude"))
                for (const auto &name : module->names) names.push_back(name.name);
            return names;
        }
        return {};
    }
} // namespace eliz::lsp

#include "driver/Loader.h"
#include "ast/Dump.h"
#include "lexer/Lexer.h"
#include "parser/Parser.h"
#include "support/Console.h"
#include "support/File.h"
#include "support/String.h"
#include <format>

namespace eliz {
    namespace fs = std::filesystem;

    namespace {
        // "./geometry" and "../shapes/circle" are next to the file importing them; anything else,
        // such as "esl/io", is in the library folders
        bool is_relative(std::string_view path) {
            return path.starts_with("./") || path.starts_with("../");
        }

        fs::path with_extension(fs::path path) {
            if (path.extension().empty()) path += ".elz";
            return path;
        }

        // the same file always gives the same key, however it was written: ./a, ../x/a, a.elz
        fs::path key_of(const fs::path &path) {
            std::error_code error;
            const fs::path canonical = fs::weakly_canonical(path, error);
            return error ? path : canonical;
        }

        // from the current folder when it's inside it, else in full: ../../../lib helps nobody
        std::string display_path(const fs::path &path) {
            const fs::path relative = fs::proximate(path);
            if (relative.begin() != relative.end() && *relative.begin() == "..") return fs::absolute(path).generic_string();
            return relative.generic_string();
        }

        // The path as it's spelt on disk, from base down. macOS and Windows ignore case, so
        // "ESL/IO" finds esl/io.elz there, but not on Linux.
        std::optional<std::string> spelling_on_disk(const fs::path &base, const fs::path &written) {
            fs::path folder = base;
            std::string spelt;
            bool differs = false;
            for (const auto &part : written) {
                if (part == "." || part == "..") {
                    folder /= part;
                    spelt += part.string() + "/";
                    continue;
                }
                std::error_code ignored;
                std::string actual = part.string();
                for (const auto &entry : fs::directory_iterator(folder, ignored)) {
                    const std::string name = entry.path().filename().string();
                    if (to_lower(name) == to_lower(part.string())) {
                        actual = name;
                        break;
                    }
                }
                if (actual != part.string()) differs = true;
                folder /= actual;
                spelt += actual + "/";
            }
            if (!differs) return std::nullopt;
            spelt.pop_back(); // the last /
            return spelt;
        }
    } // namespace

    Loader::Loader(const Options &options, Diagnostics &diags) : options_(options), diags_(diags) {
        library_folders_.push_back(executable_folder() / "lib");
        for (const auto &folder : options.library_paths) library_folders_.push_back(folder);
    }

    std::optional<const LoadedFile *> Loader::load(const fs::path &entry) {
        if (!fs::exists(entry)) {
            diags_.error("file-not-found", std::format("there's no file or folder '{}'", entry.string()));
            return std::nullopt;
        }
        if (!fs::is_regular_file(entry)) {
            diags_.error("not-a-file", std::format("'{}' is not a regular file", entry.string()));
            return std::nullopt;
        }

        const auto known = by_path_.find(key_of(entry));
        if (known != by_path_.end()) return known->second; // already imported by an earlier one

        LoadedFile &first = read_and_parse(entry, entry.string());
        resolve_new_imports();
        return &first;
    }

    bool Loader::load_prelude() {
        for (const auto &folder : library_folders_) {
            const fs::path path = folder / "esl" / "prelude.elz";
            if (!fs::is_regular_file(path)) continue;

            LoadedFile &prelude = read_and_parse(path, display_path(path));
            prelude.is_prelude = true;
            resolve_new_imports();
            return true;
        }

        std::string places;
        for (const auto &folder : library_folders_) places += std::format("\n  {}", display_path(folder));
        diags_.report(Diagnostic::error("no-prelude", "can't find the prelude, esl/prelude.elz")
                          .because(std::format("it isn't in any of the library folders:{}", places))
                          .suggest("build without it with --no-prelude"));
        return false;
    }

    // Each file's imports can add more files to the end; going by index reaches those too.
    void Loader::resolve_new_imports() {
        for (; next_to_resolve_ < files_.size(); ++next_to_resolve_) resolve_imports(files_[next_to_resolve_]);
    }

    LoadedFile &Loader::read_and_parse(const fs::path &path, std::string display_name) {
        LoadedFile &file = files_.emplace_back();
        file.source = SourceFile{.path = path, .name = std::move(display_name), .text = read_file(path)};
        by_path_[key_of(path)] = &file;
        diags_.add_source(file.source.name, file.source.text);

        const auto errors_before = diags_.error_count();
        Lexer lexer(file.source.text, file.source.name, diags_);
        const auto tokens = lexer.tokenise();
        if (options_.dump_tokens) {
            for (const Token &token : tokens) {
                console::print(std::format("Tk ({}:{}:{}): {}     [{}]\n", token.location.file, token.location.line,
                                           token.location.column, token.text, to_string(token.kind)),
                               Colour::Blue);
            }
        }

        Parser parser(tokens, diags_);
        file.ast = parser.parse_file();
        if (options_.dump_ast) ast::dump(file.ast, file.source.name);
        file.parsed_cleanly = diags_.error_count() == errors_before;
        return file;
    }

    void Loader::resolve_imports(LoadedFile &file) {
        std::map<const LoadedFile *, const ast::Import *> seen; // to catch the same file imported twice
        for (const auto &import : file.ast.imports) {
            const LoadedFile *imported = import.path.empty() ? nullptr : load_import(import, file);
            file.imports.push_back(imported);
            if (!imported) continue;

            if (imported == &file) {
                diags_.report(Diagnostic::warning("self-import", "a file can't import itself")
                                  .primary(import.path_location, "this is the file it's in")
                                  .suggest("remove the import"));
                continue;
            }

            const auto [earlier, is_first] = seen.try_emplace(imported, &import);
            if (!is_first) {
                diags_.report(Diagnostic::warning("duplicate-import", "this file is already imported")
                                  .primary(import.path_location, "imported again here")
                                  .related(earlier->second->path_location, "first imported here"));
            }
        }
    }

    const LoadedFile *Loader::load_import(const ast::Import &import, const LoadedFile &from) {
        const auto path = find_import(import, from);
        if (!path) {
            report_not_found(import, from);
            return nullptr;
        }
        warn_if_case_differs(import, *path);

        const auto known = by_path_.find(key_of(*path));
        const LoadedFile *file = known != by_path_.end() ? known->second : &read_and_parse(*path, display_path(*path));

        if (file == &from) return file; // importing itself: resolve_imports warns about that

        // Only a file that says which module it is can be imported: that name is what you write
        // before ::, as in io::println
        if (file->ast.module_name.empty() && file->parsed_cleanly) {
            const std::string module = to_snake_case(path->stem().string());
            diags_.report(Diagnostic::error("not-a-module", std::format("'{}' can't be imported", import.path))
                              .primary(import.path_location)
                              .because(std::format("'{}' has no module line, so it doesn't say what it's called",
                                                   file->source.name))
                              .suggest(std::format("put a line like `module {}` at the top of {}", module, file->source.name)));
            return nullptr;
        }
        return file;
    }

    std::optional<fs::path> Loader::find_import(const ast::Import &import, const LoadedFile &from) const {
        if (is_relative(import.path)) {
            const fs::path path = with_extension(from.source.path.parent_path() / std::string(import.path));
            if (fs::is_regular_file(path)) return path;
            return std::nullopt;
        }

        // the first library folder that has it, so a --lib-path can't replace the standard library
        for (const auto &folder : library_folders_) {
            const fs::path path = with_extension(folder / std::string(import.path));
            if (fs::is_regular_file(path)) return path;
        }
        return std::nullopt;
    }

    void Loader::warn_if_case_differs(const ast::Import &import, const fs::path &found) const {
        // the folder the written path starts from: the importing file's, or a library folder
        const fs::path written = with_extension(std::string(import.path));
        fs::path base = found;
        for ([[maybe_unused]] const auto &part : written) base = base.parent_path(); // one folder up for each part

        const auto spelt = spelling_on_disk(base, written);
        if (!spelt) return;
        std::string corrected = *spelt;
        if (fs::path(import.path).extension().empty()) corrected.resize(corrected.size() - 4); // without .elz, as written

        diags_.report(Diagnostic::warning("import-case", std::format("the file is spelt '{}' on disk", corrected))
                          .primary(import.path_location)
                          .because("this works where case is ignored, as on macOS and Windows, but not on Linux")
                          .fix("spell it the same", {{import.path_location, std::format("\"{}\"", corrected)}}));
    }

    void Loader::report_not_found(const ast::Import &import, const LoadedFile &from) const {
        auto error = Diagnostic::error("import-not-found", std::format("can't find '{}'", import.path))
                         .primary(import.path_location);

        if (is_relative(import.path)) {
            const fs::path wanted = with_extension(from.source.path.parent_path() / std::string(import.path));
            error.because(std::format("there's no {}", display_path(wanted)));

            // a misspelt name: the closest .elz file in the folder it would be in
            std::error_code ignored;
            std::string closest;
            std::size_t best = max_typo_distance(wanted.stem().string()) + 1;
            for (const auto &entry : fs::directory_iterator(wanted.parent_path(), ignored)) {
                if (entry.path().extension() != ".elz") continue;
                const std::size_t distance = edit_distance(wanted.stem().string(), entry.path().stem().string());
                if (distance < best) {
                    best = distance;
                    closest = entry.path().stem().string();
                }
            }
            if (!closest.empty()) {
                const std::string_view written = import.path;
                const std::string folder(written.substr(0, written.rfind('/') + 1)); // keeps ./ or ../x/
                const std::string corrected = std::format("\"{}{}\"", folder, closest);
                error.suggest(std::format("did you mean {}?", corrected), {{import.path_location, corrected}});
            }
        } else {
            std::string places;
            for (const auto &folder : library_folders_) places += std::format("\n  {}", display_path(folder));
            error.because(std::format("it isn't in any of the library folders:{}", places));

            // forgot the ./ in front of a file next to this one
            const fs::path beside = with_extension(from.source.path.parent_path() / std::string(import.path));
            if (fs::is_regular_file(beside)) {
                const std::string corrected = std::format("\"./{}\"", import.path);
                error.suggest(std::format("did you mean {}, the file next to this one?", corrected),
                              {{import.path_location, corrected}});
            }
        }
        diags_.report(std::move(error));
    }
} // namespace eliz

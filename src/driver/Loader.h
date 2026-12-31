#pragma once

#include "ast/Ast.h"
#include "driver/Options.h"
#include "driver/SourceFile.h"
#include "support/Diagnostic.h"
#include <deque>
#include <filesystem>
#include <map>
#include <optional>
#include <vector>

namespace eliz {
    struct LoadedFile {
        SourceFile source;
        ast::File ast;
        bool parsed_cleanly = false;
        bool in_library = false; // found in a library folder, such as esl/io
        bool is_prelude = false;
        std::vector<const LoadedFile *> imports; // one for each ast.imports; null where it couldn't be found
    };

    // Reads and parses a file, then everything it imports, then everything those import, each
    // file once however many import it. Cycles are fine: a file already loaded isn't loaded again.
    class Loader {
    public:
        Loader(const Options &options, Diagnostics &diags);

        // Nullopt if the file itself can't be read; errors in its imports are reported, not fatal
        std::optional<const LoadedFile *> load(const std::filesystem::path &entry);

        // esl/prelude, whose pub names every file sees without an import. False, with an error, if
        // it isn't in the library folders.
        bool load_prelude();

        // esl/string, which f-strings are built with, so it's loaded even without the prelude.
        // Null, with an error, if it isn't in the library folders.
        const LoadedFile *load_runtime();

        // Text to use instead of what's on disk, such as a file being edited and not yet saved
        void set_unsaved(std::map<std::filesystem::path, std::string> texts);

        // In the order they were loaded: the entry first
        const std::deque<LoadedFile> &files() const { return files_; }

    private:
        LoadedFile &read_and_parse(const std::filesystem::path &path, std::string display_name);
        std::optional<std::filesystem::path> find_in_library(const std::filesystem::path &name) const;
        void report_missing_library_file(std::string_view code, std::string_view name, std::string_view fix) const;
        void resolve_new_imports();
        void resolve_imports(LoadedFile &file);
        const LoadedFile *load_import(const ast::Import &import, const LoadedFile &from);
        std::optional<std::filesystem::path> find_import(const ast::Import &import, const LoadedFile &from) const;
        void report_not_found(const ast::Import &import, const LoadedFile &from) const;
        void warn_if_case_differs(const ast::Import &import, const std::filesystem::path &found) const;

        const Options &options_;
        Diagnostics &diags_;
        std::vector<std::filesystem::path> library_folders_; // lib/ next to eliz, then each --lib-path
        std::deque<LoadedFile> files_; // a deque, so a file never moves: its AST points into its text
        std::map<std::filesystem::path, LoadedFile *> by_path_;
        std::size_t next_to_resolve_ = 0; // files before this one have had their imports found
        std::map<std::filesystem::path, std::string> unsaved_; // by key_of the path
    };
} // namespace eliz

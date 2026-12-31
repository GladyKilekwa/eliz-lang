#pragma once

#include "lsp/Modules.h"
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string_view>
#include <vector>

namespace eliz::lsp {
    // Using a module's pub names before it's imported: completion offers them and adds the import,
    // and an unknown name or module gets a quick fix that imports it.
    class AutoImport {
    public:
        AutoImport(ModuleIndex &index, std::filesystem::path file, std::string_view text,
                   const std::vector<std::filesystem::path> &library_folders);

        // Completion items at the editor's position, from modules the file doesn't import yet
        nlohmann::json completions(const nlohmann::json &position) const;

        // Fixes for a diagnostic, in the form its data carries them: unknown-module imports the
        // module, and unknown-name writes module::name and imports it
        nlohmann::json fixes_for(const nlohmann::json &diagnostic, const std::string &uri) const;

    private:
        bool is_imported(const Module &module) const;
        bool in_prelude(std::string_view name) const;
        nlohmann::json item_of(const Module &module, const Importable &name, const nlohmann::json &replace,
                               bool qualify) const;
        nlohmann::json module_item(const Module &module, const nlohmann::json &replace) const;
        nlohmann::json imports_of(const Module &module) const; // [] when it's already imported

        std::filesystem::path file_;
        std::string_view text_;
        std::vector<const Module *> modules_;
        std::vector<std::string> prelude_;
    };
} // namespace eliz::lsp

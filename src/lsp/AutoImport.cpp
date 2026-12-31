#include "lsp/AutoImport.h"
#include "lsp/Convert.h"
#include "lsp/Imports.h"
#include <algorithm>
#include <format>

namespace eliz::lsp {
    namespace fs = std::filesystem;
    using Json = nlohmann::json;

    namespace {
        // the protocol's CompletionItemKind
        int completion_kind(Importable::Kind kind) {
            switch (kind) {
                case Importable::Kind::Function: return 3;
                case Importable::Kind::Struct: return 22;
                case Importable::Kind::Enum: return 13;
                case Importable::Kind::Interface: return 8;
                case Importable::Kind::Alias: return 18;
                case Importable::Kind::Constant: return 21;
            }
            return 1;
        }
        constexpr int module_kind = 9;

        bool is_type(Importable::Kind kind) {
            return kind == Importable::Kind::Struct || kind == Importable::Kind::Enum || kind == Importable::Kind::Interface ||
                   kind == Importable::Kind::Alias;
        }

        bool is_name_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

        // Inside a // comment or a string, nothing is offered. Counting quotes is enough for one line.
        bool in_comment_or_text(std::string_view line) {
            bool in_text = false;
            for (std::size_t i = 0; i < line.size(); ++i) {
                if (line[i] == '\\' && in_text) ++i;
                else if (line[i] == '"') in_text = !in_text;
                else if (!in_text && line.substr(i).starts_with("//")) return true;
            }
            return in_text;
        }
    } // namespace

    AutoImport::AutoImport(ModuleIndex &index, fs::path file, std::string_view text, const std::vector<fs::path> &library_folders)
        : file_(std::move(file)), text_(text), modules_(index.modules_for(file_, library_folders)),
          prelude_(index.prelude_names(library_folders)) {}

    bool AutoImport::is_imported(const Module &module) const {
        std::error_code ignored;
        for (const WrittenImport &import : written_imports(text_)) {
            if (import.path == module.import_path) return true;
            const bool relative = import.path.starts_with("./") || import.path.starts_with("../");
            if (relative && fs::equivalent(file_.parent_path() / (import.path + ".elz"), module.file, ignored)) return true;
        }
        return false;
    }

    bool AutoImport::in_prelude(std::string_view name) const { return std::ranges::contains(prelude_, name); }

    Json AutoImport::imports_of(const Module &module) const {
        if (is_imported(module)) return Json::array();
        return Json::array({import_edit(text_, module.import_path)});
    }

    Json AutoImport::item_of(const Module &module, const Importable &name, const Json &replace, bool qualify) const {
        Json item = {
            {"label", name.name},
            {"labelDetails", {{"description", module.import_path}}},
            {"kind", completion_kind(name.kind)},
            {"detail", std::format("{}::{}", module.name, name.signature)},
            {"filterText", name.name},
            {"sortText", "~" + name.name}, // after the names already in reach
            {"textEdit", {{"range", replace}, {"newText", qualify ? module.name + "::" + name.name : name.name}}},
            {"additionalTextEdits", imports_of(module)},
        };
        if (!name.doc.empty()) item["documentation"] = name.doc;
        return item;
    }

    Json AutoImport::module_item(const Module &module, const Json &replace) const {
        return {
            {"label", module.name},
            {"labelDetails", {{"description", module.import_path}}},
            {"kind", module_kind},
            {"detail", std::format("import \"{}\"", module.import_path)},
            {"sortText", "~" + module.name},
            {"textEdit", {{"range", replace}, {"newText", module.name}}},
            {"additionalTextEdits", imports_of(module)},
        };
    }

    Json AutoImport::completions(const Json &position) const {
        const std::size_t cursor = offset_of(text_, position);
        const std::size_t newline = cursor == 0 ? std::string_view::npos : text_.rfind('\n', cursor - 1);
        const std::size_t line_start = newline == std::string_view::npos ? 0 : newline + 1;
        const std::string_view line = text_.substr(line_start, cursor - line_start);
        Json items = Json::array();
        if (in_comment_or_text(line) || line.find("import") != std::string_view::npos) return items;

        std::size_t word_start = line.size();
        while (word_start > 0 && is_name_char(line[word_start - 1])) --word_start;
        const std::string_view before = line.substr(0, word_start);
        Json start = position;
        start["character"] = position["character"].get<int>() - static_cast<int>(line.size() - word_start); // names are ASCII
        const Json replace = {{"start", start}, {"end", position}};

        if (before.ends_with(".")) return items; // a field or method: the extension finds those

        // geometry::ar, where geometry isn't imported yet
        if (before.ends_with("::")) {
            std::size_t module_start = before.size() - 2;
            while (module_start > 0 && is_name_char(before[module_start - 1])) --module_start;
            const std::string_view module_name = before.substr(module_start, before.size() - 2 - module_start);
            const bool after_at = module_start > 0 && before[module_start - 1] == '@';
            for (const Module *module : modules_) {
                if (module->name != module_name || is_imported(*module)) continue;
                for (const Importable &name : module->names)
                    if (!after_at || is_type(name.kind)) items.push_back(item_of(*module, name, replace, false));
            }
            return items;
        }

        if (word_start == line.size()) return items; // nothing typed yet: too many to be useful
        const bool after_at = before.ends_with("@");
        for (const Module *module : modules_) {
            if (is_imported(*module)) continue;
            if (!after_at) items.push_back(module_item(*module, replace));
            for (const Importable &name : module->names) {
                if (in_prelude(name.name) || (after_at && !is_type(name.kind))) continue;
                items.push_back(item_of(*module, name, replace, true));
            }
        }
        return items;
    }

    Json AutoImport::fixes_for(const Json &diagnostic, const std::string &uri) const {
        Json actions = Json::array();
        const std::string code = diagnostic.value("code", "");
        if (code != "unknown-module" && code != "unknown-name") return actions;
        if (!diagnostic.contains("range")) return actions;
        const Json &range = diagnostic["range"];
        const std::size_t from = offset_of(text_, range["start"]);
        const std::size_t to = offset_of(text_, range["end"]);
        const std::string written(text_.substr(from, to - from));

        const auto action = [&](std::string title, Json edits) {
            actions.push_back({{"title", std::move(title)}, {"preferred", false}, {"changes", {{uri, std::move(edits)}}}});
        };
        for (const Module *module : modules_) {
            if (code == "unknown-module" && module->name == written) {
                action(std::format("Import \"{}\"", module->import_path), imports_of(*module));
                continue;
            }
            if (code != "unknown-name") continue;
            for (const Importable &name : module->names) {
                if (name.name != written) continue;
                Json edits = imports_of(*module);
                edits.push_back({{"range", range}, {"newText", module->name + "::" + name.name}});
                action(std::format("Use {}::{} from \"{}\"", module->name, name.name, module->import_path), std::move(edits));
            }
        }
        if (actions.size() == 1) actions[0]["preferred"] = true; // the only module it could mean
        return actions;
    }
} // namespace eliz::lsp

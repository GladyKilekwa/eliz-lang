#include "lsp/Server.h"
#include "driver/Analysis.h"
#include "driver/Package.h"
#include "format/Formatter.h"
#include "lsp/AutoImport.h"
#include "lsp/Convert.h"
#include "lsp/Modules.h"
#include "support/File.h"
#include "lsp/Transport.h"
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace eliz::lsp {
    namespace fs = std::filesystem;

    namespace {
        // JSON-RPC's error codes
        constexpr int method_not_found = -32601;
        constexpr int internal_error = -32603;

        // the protocol's DiagnosticSeverity and DiagnosticTag
        int severity_of(Severity severity) {
            switch (severity) {
                case Severity::Error: return 1;
                case Severity::Warning: return 2;
                case Severity::Note: return 3;
            }
            return 1;
        }
        constexpr int unnecessary = 1; // shown faded

        bool same_file(const fs::path &a, const fs::path &b) {
            std::error_code ignored;
            return fs::equivalent(a, b, ignored);
        }

        // The places diagnostics point at are files by their display name; the editor wants URIs.
        // An open file keeps the URI the editor gave it: written another way (c: or C:, %3A or :),
        // the editor may not see it's the same file.
        class Places {
        public:
            Places(const Analysis &analysis, const Diagnostics &diags, const std::map<std::string, std::string> &open)
                : diags_(diags) {
                for (const LoadedFile &file : analysis.loader().files()) {
                    std::string uri = uri_of(file.source.path);
                    for (const auto &[open_uri, text] : open) {
                        if (same_file(path_of(open_uri), file.source.path)) uri = open_uri;
                    }
                    uris_[file.source.name] = std::move(uri);
                }
            }

            bool knows(std::string_view file) const { return uris_.contains(std::string(file)); }
            std::string uri(std::string_view file) const { return uris_.at(std::string(file)); }
            Json range(const SourceLocation &location) const { return range_of(location, diags_.source(location.file)); }
            Json location(const SourceLocation &location) const {
                return {{"uri", uri(location.file)}, {"range", range(location)}};
            }

        private:
            const Diagnostics &diags_;
            std::map<std::string, std::string> uris_; // display name -> URI
        };

        // A suggestion's edits, ready to apply: a code action takes them from the diagnostic's data
        Json fix_of(const Suggestion &suggestion, const Places &places) {
            Json changes = Json::object();
            for (const Edit &edit : suggestion.edits) {
                if (!places.knows(edit.location.file)) return nullptr;
                changes[places.uri(edit.location.file)].push_back(
                    {{"range", places.range(edit.location)}, {"newText", edit.replacement}});
            }
            return {{"title", suggestion.message}, {"preferred", suggestion.certain}, {"changes", changes}};
        }

        // The headline first, as the editor shows only that in narrow places, then what the
        // terminal shows under the code
        std::string message_of(const Diagnostic &diagnostic) {
            std::string message = diagnostic.message;
            for (const Label &label : diagnostic.labels)
                if (label.primary && !label.message.empty()) message += "\n" + label.message;
            if (!diagnostic.why.empty()) message += "\nwhy: " + diagnostic.why;
            for (const Suggestion &suggestion : diagnostic.suggestions)
                message += (suggestion.certain ? "\nfix: " : "\ntry: ") + suggestion.message;
            return message;
        }

        Json diagnostic_of(const Diagnostic &diagnostic, const Places &places) {
            const SourceLocation *at = diagnostic.primary_location();
            const Json start_of_file = {{"start", {{"line", 0}, {"character", 0}}}, {"end", {{"line", 0}, {"character", 0}}}};
            Json result = {
                {"range", at ? places.range(*at) : start_of_file},
                {"severity", severity_of(diagnostic.severity)},
                {"code", diagnostic.code},
                {"source", "eliz"},
                {"message", message_of(diagnostic)},
            };
            if (diagnostic.code == "never-used") result["tags"] = {unnecessary};

            Json related = Json::array();
            for (const Label &label : diagnostic.labels) {
                if (label.primary || !places.knows(label.location.file)) continue;
                related.push_back({{"location", places.location(label.location)}, {"message", label.message}});
            }
            if (!related.empty()) result["relatedInformation"] = related;

            Json fixes = Json::array();
            for (const Suggestion &suggestion : diagnostic.suggestions) {
                if (suggestion.edits.empty()) continue;
                if (Json fix = fix_of(suggestion, places); !fix.is_null()) fixes.push_back(std::move(fix));
            }
            if (!fixes.empty()) result["data"] = {{"fixes", fixes}};
            return result;
        }

        class Server {
        public:
            int run() {
                while (const auto message = transport_.read()) {
                    if (message->is_discarded()) continue;
                    handle(*message);
                    if (exiting_) return shut_down_ ? 0 : 1;
                    // a burst of typing sends a change for each key: only the last one is checked
                    if (stale_ && !transport_.has_more()) check_open_files();
                }
                std::cerr << "eliz lsp: the input ended without an exit message\n";
                return 1;
            }

        private:
            void handle(const Json &message) {
                const std::string method = message.value("method", "");
                const Json params = message.value("params", Json::object());
                const bool is_request = message.contains("id");
                try {
                    // a question is about the code as it is now, not as it was a few keys ago
                    if (is_request && stale_ && method != "shutdown") check_open_files();
                    if (is_request) respond(message["id"], method, params);
                    else notice(method, params);
                } catch (const std::exception &problem) {
                    if (is_request) reply_error(message["id"], internal_error, problem.what());
                }
            }

            void respond(const Json &id, const std::string &method, const Json &params) {
                if (method == "initialize") return reply(id, initialize(params));
                if (method == "shutdown") {
                    shut_down_ = true;
                    return reply(id, nullptr);
                }
                if (method == "textDocument/codeAction") return reply(id, code_actions(params));
                if (method == "textDocument/completion") return reply(id, completions(params));
                if (method == "textDocument/formatting") return reply(id, formatting(params));
                reply_error(id, method_not_found, "eliz lsp doesn't know " + method);
            }

            void notice(const std::string &method, const Json &params) {
                if (method == "exit") {
                    exiting_ = true;
                } else if (method == "textDocument/didOpen") {
                    const Json &document = params["textDocument"];
                    open_[document["uri"]] = document["text"];
                    stale_ = true;
                } else if (method == "textDocument/didChange") {
                    // the whole text each time, as initialize asked for
                    const Json &changes = params["contentChanges"];
                    if (!changes.empty()) open_[params["textDocument"]["uri"]] = changes.back()["text"];
                    stale_ = true;
                } else if (method == "textDocument/didClose") {
                    const std::string uri = params["textDocument"]["uri"];
                    open_.erase(uri);
                    publish(uri, Json::array());
                    stale_ = true; // a file importing it now sees what's on disk
                }
            }

            Json initialize(const Json &params) {
                const Json options = params.value("initializationOptions", Json::object());
                for (const auto &folder : options.value("importPaths", Json::array()))
                    if (folder.is_string()) library_paths_.push_back(folder);
                const Json full_text = 1;
                return {
                    {"capabilities",
                     {
                         {"textDocumentSync", {{"openClose", true}, {"change", full_text}}},
                         {"codeActionProvider", {{"codeActionKinds", {"quickfix"}}}},
                         {"documentFormattingProvider", true},
                         {"completionProvider", {{"triggerCharacters", {":", "@"}}}},
                     }},
                    {"serverInfo", {{"name", "eliz"}, {"version", ELIZ_VERSION}}},
                };
            }

            // The fixes travel in each diagnostic's data, so they always match what's shown
            Json code_actions(const Json &params) const {
                Json actions = Json::array();
                for (const Json &diagnostic : params["context"].value("diagnostics", Json::array())) {
                    if (!diagnostic.contains("data")) continue;
                    for (const Json &fix : diagnostic["data"].value("fixes", Json::array())) {
                        // string:: used twice gives the same import twice
                        const bool known = std::ranges::any_of(actions, [&](const Json &action) { return action["title"] == fix["title"]; });
                        if (known) continue;
                        actions.push_back({
                            {"title", fix["title"]},
                            {"kind", "quickfix"},
                            {"diagnostics", {diagnostic}},
                            {"isPreferred", fix["preferred"]},
                            {"edit", {{"changes", fix["changes"]}}},
                        });
                    }
                }
                return actions;
            }

            Json completions(const Json &params) {
                const std::string uri = params["textDocument"]["uri"];
                const auto open = open_.find(uri);
                if (open == open_.end()) return Json::array();
                const AutoImport imports(modules_, path_of(uri), open->second, library_folders());
                return imports.completions(params["position"]);
            }

            // The whole file in one edit; none when it's already formatted, or can't be
            Json formatting(const Json &params) const {
                const auto open = open_.find(params["textDocument"]["uri"]);
                if (open == open_.end()) return Json::array();
                const auto formatted = format::format_source(open->second);
                if (!formatted || *formatted == open->second) return Json::array();
                return Json::array({{{"range", whole_range(open->second)}, {"newText", *formatted}}});
            }

            // as the Loader looks: lib/ next to eliz, then the editor's eliz.importPaths
            std::vector<fs::path> library_folders() const {
                std::vector<fs::path> folders{executable_folder() / "lib"};
                for (const auto &folder : library_paths_) folders.push_back(folder);
                return folders;
            }

            // Each open file is checked as a program of its own, with the unsaved text of the
            // others: one may import another
            void check_open_files() {
                stale_ = false;
                std::map<fs::path, std::string> unsaved;
                for (const auto &[uri, text] : open_) unsaved[path_of(uri)] = text;
                for (const auto &[uri, text] : open_) check(uri, unsaved);
            }

            void check(const std::string &uri, const std::map<fs::path, std::string> &unsaved) {
                const fs::path path = path_of(uri);
                if (!fs::is_regular_file(path)) return; // not saved anywhere yet, so its imports can't be found

                Options options;
                options.command = Command::Build;
                options.inputs = {path.string()};
                options.library_paths = library_paths_;
                options.prelude = uses_prelude(path);

                Diagnostics diags;
                Analysis analysis(options, diags);
                analysis.run(unsaved);
                const std::vector<Diagnostic> found = diags.take();
                const Places places(analysis, diags, open_);

                Json diagnostics = Json::array();
                for (const Diagnostic &diagnostic : found) {
                    const SourceLocation *at = diagnostic.primary_location();
                    const bool here = !at || (places.knows(at->file) && same_file(path_of(places.uri(at->file)), path));
                    if (here) diagnostics.push_back(diagnostic_of(diagnostic, places));
                }
                add_import_fixes(uri, diagnostics);
                publish(uri, std::move(diagnostics));
            }

            // The compiler only knows the modules a file imports; the ones it could import are found here
            void add_import_fixes(const std::string &uri, Json &diagnostics) {
                const bool unknown = std::ranges::any_of(diagnostics, [](const Json &diagnostic) {
                    return diagnostic["code"] == "unknown-module" || diagnostic["code"] == "unknown-name";
                });
                if (!unknown) return; // the library needn't be looked through
                const AutoImport imports(modules_, path_of(uri), open_.at(uri), library_folders());
                for (Json &diagnostic : diagnostics) {
                    for (Json &fix : imports.fixes_for(diagnostic, uri)) diagnostic["data"]["fixes"].push_back(std::move(fix));
                }
            }

            // eliz.toml can turn the prelude off for its package
            static bool uses_prelude(const fs::path &file) {
                const auto toml_file = find_package_file(file.parent_path());
                if (!toml_file) return true;
                Diagnostics ignored; // eliz build reports what's wrong with it
                const auto package = load_package(*toml_file, ignored);
                ignored.clear();
                return !package || package->prelude;
            }

            void publish(const std::string &uri, Json diagnostics) {
                transport_.write({{"jsonrpc", "2.0"},
                                  {"method", "textDocument/publishDiagnostics"},
                                  {"params", {{"uri", uri}, {"diagnostics", std::move(diagnostics)}}}});
            }

            void reply(const Json &id, Json result) {
                transport_.write({{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}});
            }

            void reply_error(const Json &id, int code, const std::string &message) {
                transport_.write({{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", code}, {"message", message}}}});
            }

            Transport transport_;
            std::map<std::string, std::string> open_; // uri -> its text in the editor
            std::vector<std::string> library_paths_;
            ModuleIndex modules_;
            bool stale_ = false;     // something changed since the open files were last checked
            bool shut_down_ = false;
            bool exiting_ = false;
        };
    } // namespace

    int serve() { return Server().run(); }
} // namespace eliz::lsp

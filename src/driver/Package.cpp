#include "driver/Package.h"
#include "support/File.h"
#include "support/String.h"
#include <array>
#include <cctype>
#include <format>
#include <toml++/toml.hpp>

namespace eliz {
    namespace fs = std::filesystem;

    bool is_valid_package_name(std::string_view name) {
        if (name.empty() || !std::isalpha(static_cast<unsigned char>(name[0]))) return false;
        for (const char c : name) {
            const bool allowed = std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
            if (!allowed) return false;
        }
        return true;
    }

    std::optional<fs::path> find_package_file(const fs::path &start) {
        std::error_code error;
        fs::path folder = fs::absolute(start, error);
        if (error) return std::nullopt;

        while (true) {
            const fs::path candidate = folder / "eliz.toml";
            if (fs::is_regular_file(candidate, error)) return candidate;
            if (folder == folder.parent_path()) return std::nullopt; // reached the top: / or a drive such as C:
            folder = folder.parent_path();
        }
    }

    namespace {
        // Reads the values out of an eliz.toml, reporting what's wrong at its place in the file.
        class PackageReader {
        public:
            PackageReader(std::string_view file, Diagnostics &diags) : file_(file), diags_(diags) {}

            SourceLocation where(const toml::source_region &region) const {
                const bool one_line = region.begin.line == region.end.line && region.end.column > region.begin.column;
                return SourceLocation{.file = file_,
                                      .line = region.begin.line,
                                      .column = region.begin.column,
                                      .length = one_line ? region.end.column - region.begin.column : 0};
            }

            // The [section] as a table, or null if it isn't there
            const toml::table *section(const toml::table &root, std::string_view name) {
                const toml::node *node = root.get(name);
                if (!node) return nullptr;
                if (const auto *table = node->as_table()) return table;
                diags_.report(Diagnostic::error("wrong-type", std::format("'{}' must be a section, written [{}]", name, name))
                                  .primary(where(node->source())));
                return nullptr;
            }

            std::optional<std::string> text(const toml::table &table, std::string_view key) {
                const toml::node *node = table.get(key);
                if (!node) return std::nullopt;
                if (const auto *value = node->as_string()) return value->get();
                report_wrong_type(*node, key, "text in quotes, as in \"hello\"");
                return std::nullopt;
            }

            std::optional<bool> flag(const toml::table &table, std::string_view key) {
                const toml::node *node = table.get(key);
                if (!node) return std::nullopt;
                if (const auto *value = node->as_boolean()) return value->get();
                report_wrong_type(*node, key, "true or false");
                return std::nullopt;
            }

            // A misspelt key would quietly do nothing, so anything unknown gets a warning.
            template <std::size_t Count>
            void warn_unknown_keys(const toml::table &table, std::string_view section_name,
                                   const std::array<std::string_view, Count> &known) {
                for (const auto &[key, node] : table) {
                    const std::string_view name = key.str();
                    if (std::ranges::find(known, name) != known.end()) continue;

                    std::string message = std::format("[{}] has no '{}'", section_name, name);
                    if (section_name.empty() && node.is_table()) message = std::format("unknown section [{}]", name);
                    if (section_name.empty() && !node.is_table()) message = std::format("'{}' isn't inside a section", name);
                    auto warning = Diagnostic::warning("unknown-key", message).primary(where(key.source()), "this is ignored");
                    if (section_name.empty() && !node.is_table()) {
                        warning.because("everything goes under a [section] header, such as [package]");
                        diags_.report(std::move(warning));
                        continue;
                    }

                    std::string_view closest;
                    std::size_t best = max_typo_distance(name) + 1;
                    for (const std::string_view candidate : known) {
                        const std::size_t distance = edit_distance(name, candidate);
                        if (distance < best) {
                            best = distance;
                            closest = candidate;
                        }
                    }
                    if (!closest.empty())
                        warning.suggest(std::format("did you mean '{}'?", closest), {{where(key.source()), std::string(closest)}});
                    diags_.report(std::move(warning));
                }
            }

        private:
            void report_wrong_type(const toml::node &node, std::string_view key, std::string_view wanted) {
                diags_.report(Diagnostic::error("wrong-type", std::format("'{}' must be {}", key, wanted))
                                  .primary(where(node.source())));
            }

            std::string_view file_;
            Diagnostics &diags_;
        };
    } // namespace

    std::optional<Package> load_package(const fs::path &toml_file, Diagnostics &diags) {
        const std::string text = read_file(toml_file);
        const std::string_view file = diags.add_source(fs::proximate(toml_file).generic_string(), text);
        PackageReader reader(file, diags);
        const auto errors_before = diags.error_count();

        toml::table root;
        try {
            root = toml::parse(text, file);
        } catch (const toml::parse_error &error) {
            diags.report(Diagnostic::error("bad-toml", std::format("'{}' isn't valid TOML", file))
                             .primary(reader.where(error.source()))
                             .because(std::string(error.description())));
            return std::nullopt;
        }

        reader.warn_unknown_keys(root, "", std::array<std::string_view, 3>{"package", "build", "dependencies"});

        Package package;
        package.root = toml_file.parent_path();

        const toml::table *info = reader.section(root, "package");
        if (!info) {
            diags.report(Diagnostic::error("no-package-section", std::format("'{}' has no [package] section", file))
                             .because("it says what the package is called and which file to build")
                             .suggest("add one, as in:  [package]  name = \"hello\""));
            return std::nullopt;
        }
        reader.warn_unknown_keys(*info, "package", std::array<std::string_view, 4>{"name", "version", "kind", "entry"});

        // name: required, and usable as a folder and module name
        if (const auto name = reader.text(*info, "name")) {
            package.name = *name;
            if (!is_valid_package_name(package.name))
                diags.report(Diagnostic::error("bad-package-name", std::format("'{}' can't be a package name", package.name))
                                 .primary(reader.where(info->get("name")->source()))
                                 .because("a package name has letters, digits, '-' and '_', and starts with a letter"));
        } else if (!info->get("name")) {
            diags.report(Diagnostic::error("no-package-name", "the package has no name")
                             .primary(reader.where(info->source()), "name = \"...\" goes in this section"));
        }

        package.version = reader.text(*info, "version").value_or("0.1.0");

        // kind: "app" or "lib"
        if (const auto kind = reader.text(*info, "kind")) {
            if (*kind == "lib") {
                package.kind = PackageKind::Library;
            } else if (*kind != "app") {
                const SourceLocation at = reader.where(info->get("kind")->source());
                auto error = Diagnostic::error("bad-package-kind", std::format("'{}' isn't a kind of package", *kind))
                                 .primary(at)
                                 .because("a package is an \"app\", which runs, or a \"lib\", which others import");
                const bool looks_like_lib = edit_distance(*kind, "lib") < edit_distance(*kind, "app");
                const std::string_view guess = looks_like_lib ? "\"lib\"" : "\"app\"";
                error.suggest(std::format("did you mean {}?", guess), {{at, std::string(guess)}});
                diags.report(std::move(error));
            }
        }

        // entry: the file to build, from the package's folder
        const bool is_app = package.kind == PackageKind::App;
        const std::string default_entry = is_app ? "src/main.elz" : "src/lib.elz";
        const auto written_entry = reader.text(*info, "entry");
        package.entry = package.root / written_entry.value_or(default_entry);
        if (!fs::is_regular_file(package.entry)) {
            if (written_entry) {
                diags.report(Diagnostic::error("file-not-found", std::format("there's no file '{}' in the package", *written_entry))
                                 .primary(reader.where(info->get("entry")->source())));
            } else if (!info->get("entry")) {
                diags.report(Diagnostic::error("file-not-found", std::format("there's no file '{}' in the package", default_entry))
                                 .primary(reader.where(info->source()),
                                          std::format("without an entry = \"...\" here, it's {}", default_entry)));
            }
        }

        // [build]: optional, as is everything in it
        package.output = package.root / "build" / package.name;
        if (const toml::table *build = reader.section(root, "build")) {
            reader.warn_unknown_keys(*build, "build", std::array<std::string_view, 2>{"prelude", "output"});
            package.prelude = reader.flag(*build, "prelude").value_or(true);
            if (const auto output = reader.text(*build, "output")) package.output = package.root / *output;
        }

        if (const toml::table *dependencies = reader.section(root, "dependencies"); dependencies && !dependencies->empty()) {
            diags.report(Diagnostic::warning("not-supported", "dependencies aren't supported yet, so these are ignored")
                             .primary(reader.where(dependencies->source())));
        }

        if (diags.error_count() != errors_before) return std::nullopt;
        return package;
    }
} // namespace eliz

#include "driver/Format.h"
#include "driver/Package.h"
#include "format/Formatter.h"
#include "support/Console.h"
#include "support/File.h"
#include <filesystem>
#include <format>
#include <fstream>
#include <vector>

namespace eliz {
    namespace fs = std::filesystem;

    namespace {
        // A folder's .elz files, without those in hidden folders or build/, which aren't code to keep
        void add_folder(const fs::path &folder, std::vector<fs::path> &files) {
            std::error_code ignored;
            auto entry = fs::recursive_directory_iterator(folder, ignored);
            for (; entry != fs::recursive_directory_iterator(); entry.increment(ignored)) {
                const std::string name = entry->path().filename().string();
                if (entry->is_directory(ignored) && (name.starts_with(".") || name == "build" || name == "node_modules")) {
                    entry.disable_recursion_pending();
                } else if (entry->path().extension() == ".elz") {
                    files.push_back(entry->path());
                }
            }
        }

        std::optional<std::vector<fs::path>> files_to_format(const Options &options, Diagnostics &diags) {
            std::vector<fs::path> files;
            for (const auto &input : options.inputs) {
                if (fs::is_directory(input)) add_folder(input, files);
                else if (fs::is_regular_file(input)) files.push_back(input);
                else diags.error("file-not-found", std::format("there's no file or folder '{}'", input));
            }
            if (!options.inputs.empty()) return files;

            const auto toml_file = find_package_file(fs::current_path());
            if (!toml_file) {
                diags.report(Diagnostic::error("no-input", "there's nothing to format here")
                                 .because("no file was given, and there's no eliz.toml in this folder or any folder above it")
                                 .suggest("format a file with eliz fmt main.elz, or a folder with eliz fmt src"));
                return std::nullopt;
            }
            add_folder(toml_file->parent_path(), files);
            return files;
        }

        std::string shown(const fs::path &path) { return fs::proximate(path).generic_string(); }
    } // namespace

    int format_files(const Options &options, Diagnostics &diags) {
        const auto files = files_to_format(options, diags);
        if (!files) {
            diags.flush();
            return 1;
        }

        int unformatted = 0;
        for (const auto &file : *files) {
            const std::string text = read_file(file);
            const auto formatted = format::format_source(text);
            if (!formatted) {
                diags.report(Diagnostic::warning("not-formatted", std::format("couldn't format {}", shown(file)))
                                 .because("it has text that isn't Eliz, such as a string that never ends")
                                 .suggest(std::format("build it to see where: eliz build {}", shown(file))));
                continue;
            }
            if (*formatted == text) continue;
            ++unformatted;
            if (options.check_only) {
                console::print(std::format("{} isn't formatted\n", shown(file)));
                continue;
            }
            std::ofstream(file, std::ios::binary) << *formatted;
            console::print(std::format("formatted {}\n", shown(file)));
        }
        diags.flush();
        if (options.check_only && unformatted > 0) return 1;
        return diags.has_errors() ? 1 : 0;
    }
} // namespace eliz

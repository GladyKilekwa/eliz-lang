#include "driver/NewPackage.h"
#include "support/Console.h"
#include <cctype>
#include <format>
#include <fstream>
#include <string>
#include <vector>

namespace eliz {
    namespace {
        namespace fs = std::filesystem;

        struct NewFile {
            fs::path path; // inside the package
            std::string contents;
        };

        void report_bad_name(std::string_view name, Diagnostics &diags) {
            diags.report(Diagnostic::error("bad-package-name", std::format("'{}' can't be a package name", name))
                             .because("a package name has letters, digits, '-' and '_', and starts with a letter")
                             .suggest("for example: eliz new my-app"));
        }

        // my-math_lib becomes MyMathLib, the way modules are named
        std::string module_name(std::string_view package) {
            std::string result;
            bool start_of_word = true;
            for (const char c : package) {
                if (c == '-' || c == '_') {
                    start_of_word = true;
                    continue;
                }
                result += start_of_word ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
                start_of_word = false;
            }
            return result;
        }

        std::vector<NewFile> package_files(std::string_view name, PackageKind kind) {
            const bool is_app = kind == PackageKind::App;
            const std::string entry = is_app ? "src/main.elz" : "src/lib.elz";

            std::vector<NewFile> files;
            files.push_back({"eliz.toml", std::format(R"([package]
name = "{}"
version = "0.1.0"
kind = "{}"
entry = "{}"

[build]
prelude = true
output = "build/{}"

[dependencies]
)",
                                                      name, is_app ? "app" : "lib", entry, name)});

            if (is_app) {
                files.push_back({entry, std::format(R"(import "ESL/IO"

funct main() @i32 {{
    IO::println("Hello from {}!")
    return 0
}}
)",
                                                    name)});
            } else {
                files.push_back({entry, std::format(R"(module {}

pub funct add(a @i32, b @i32) @i32 = a + b
)",
                                                    module_name(name))});
            }

            files.push_back({".gitignore", "build/\n"});

            const std::string_view how = is_app ? "Run it with `eliz run`, or build it with `eliz build`."
                                                : "Build it with `eliz build`.";
            files.push_back({"README.md", std::format("# {}\n\n{}\n", name, how)});
            return files;
        }

        bool write_file(const fs::path &path, std::string_view contents, Diagnostics &diags) {
            std::error_code error;
            fs::create_directories(path.parent_path(), error);
            std::ofstream out(path, std::ios::binary); // binary: \n stays \n on Windows too
            out << contents;
            if (!error && out) return true;

            diags.error("cant-write", std::format("couldn't write '{}'", path.string()));
            return false;
        }

        // ✔ created package 'hello' (an app) in hello/, then the files, then what to do next
        void print_created(std::string_view name, PackageKind kind, const fs::path &folder,
                           const std::vector<std::string> &written, const std::vector<std::string> &kept,
                           bool is_new_folder) {
            const std::string_view tick = console::supports_unicode() ? "✔" : "+";
            const std::string_view what = kind == PackageKind::App ? "an app" : "a library";
            const std::string where = is_new_folder ? std::format(" in {}/", folder.filename().string()) : "";
            console::print(console::colourise(std::format("{} created package '{}' ({}){}", tick, name, what, where),
                                              Colour::Green, TextStyle::Bold) +
                           '\n');

            for (const auto &file : written) console::print(std::format("    {}\n", file));
            for (const auto &file : kept)
                console::print(console::colourise(std::format("    {} (already there, kept)\n", file), Colour::BrightBlack));

            const std::string run = kind == PackageKind::App ? "eliz run" : "eliz build";
            const std::string next = is_new_folder ? std::format("cd {} && {}", folder.filename().string(), run) : run;
            console::print(std::format("\n  next: {}\n", console::colourise(next, Colour::Cyan)));
        }

        // Writes the package's files into folder, keeping any that are already there.
        int create(std::string_view name, PackageKind kind, const fs::path &folder, bool is_new_folder,
                   Diagnostics &diags) {
            std::vector<std::string> written;
            std::vector<std::string> kept;
            for (const auto &file : package_files(name, kind)) {
                const fs::path path = folder / file.path;
                if (fs::exists(path)) {
                    kept.push_back(file.path.generic_string());
                    continue;
                }
                if (!write_file(path, file.contents, diags)) return 1;
                written.push_back(file.path.generic_string());
            }
            print_created(name, kind, folder, written, kept, is_new_folder);
            return 0;
        }
    } // namespace

    int new_package(std::string_view name, PackageKind kind, Diagnostics &diags) {
        if (!is_valid_package_name(name)) {
            report_bad_name(name, diags);
            return 1;
        }

        const fs::path folder = fs::current_path() / name;
        if (fs::exists(folder)) {
            diags.report(Diagnostic::error("already-exists", std::format("there's already a '{}' here", name))
                             .suggest(std::format("to make it a package, run eliz init inside it: cd {} && eliz init", name)));
            return 1;
        }
        return create(name, kind, folder, true, diags);
    }

    int init_package(const fs::path &folder, PackageKind kind, Diagnostics &diags) {
        const std::string name = folder.filename().string();
        if (!is_valid_package_name(name)) {
            report_bad_name(name, diags);
            return 1;
        }
        if (fs::exists(folder / "eliz.toml")) {
            diags.error("already-exists", "this folder is already a package: it has an eliz.toml");
            return 1;
        }
        return create(name, kind, folder, false, diags);
    }
} // namespace eliz

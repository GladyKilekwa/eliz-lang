#include "driver/Driver.h"
#include "driver/NewPackage.h"
#include "driver/Package.h"
#include "driver/Loader.h"
#include "driver/SourceFile.h"
#include "driver/Toolchain.h"
#include "ast/Dump.h"
#include "parser/Parser.h"
#include "sema/Checker.h"
#include "support/Console.h"
#include "lexer/Highlight.h"
#include "lexer/Lexer.h"
#include "support/File.h"
#include <deque>
#include <filesystem>
#include <algorithm>
#include <format>
#include <llvm/Config/llvm-config.h>
#include <map>
#include <print>

namespace eliz {
    int run(const Options &options, Diagnostics &diags) {

        switch (options.command) {
            case Command::Build: {
                const auto build = with_package(options, diags);
                if (!build) return 1;
                return compile(*build, diags);
            }
            case Command::Run: {
                const auto build = with_package(options, diags);
                if (!build) return 1;
                if (compile(*build, diags) != 0) return 1;
                diags.error("not-supported", "it checks out, but running isn't supported yet: there's no code generation");
                return 1;
            }
            case Command::New: {
                const PackageKind kind = options.library ? PackageKind::Library : PackageKind::App;
                if (options.inputs.empty()) {
                    diags.report(Diagnostic::error("no-name", "'eliz new' needs a name for the package")
                                     .suggest("for example: eliz new hello"));
                    return 1;
                }
                const int result = new_package(options.inputs[0], kind, diags);
                diags.flush();
                return result;
            }
            case Command::Init: {
                const PackageKind kind = options.library ? PackageKind::Library : PackageKind::App;
                const int result = init_package(std::filesystem::current_path(), kind, diags);
                diags.flush();
                return result;
            }
            case Command::Help:
                return print_help(options.help_topic, diags);
            case Command::Version: {
                console::print(std::format("Eliz version {} (LLVM {})\n", ELIZ_VERSION, LLVM_VERSION_STRING));
                return 0;
            }
            case Command::None:
                console::print(std::format("The Eliz compiler\nPowered by LLVM {}\n", LLVM_VERSION_STRING));

                return 0;
        }

        if (diags.has_errors()) return 1;

        return 0;
    }

    namespace {
        // a path the way people expect to read it: from the current folder, with / even on Windows
        std::string display_path(const std::filesystem::path &path) {
            return std::filesystem::proximate(path).generic_string();
        }

        Options with_package_inputs(Options options, const Package &package) {
            options.inputs = {display_path(package.entry)};
            if (options.output.empty()) options.output = display_path(package.output);
            options.prelude = options.prelude && package.prelude; // --no-prelude wins over the file
            console::print(Stream::Err, console::colourise(std::format("checking {} {} ({})\n", package.name, package.version,
                                                                       options.inputs[0]),
                                                           Colour::BrightBlack));
            return options;
        }

        void report_no_input(Diagnostics &diags) {
            diags.report(Diagnostic::error("no-input", "there's nothing to build here")
                             .because("no file was given, and there's no eliz.toml in this folder or any folder above it")
                             .suggest("build one file with eliz build main.elz, or make a package with eliz new <name>"));
        }
    } // namespace

    std::optional<Options> with_package(const Options &options, Diagnostics &diags) {
        // eliz build main.elz: just the files
        const bool one_folder = options.inputs.size() == 1 && std::filesystem::is_directory(options.inputs[0]);
        if (!options.inputs.empty() && !one_folder) return options;

        std::optional<std::filesystem::path> toml_file;
        if (one_folder) {
            // eliz build hello: that folder must be the package, not just inside one
            const std::filesystem::path folder = options.inputs[0];
            if (std::filesystem::is_regular_file(folder / "eliz.toml")) toml_file = folder / "eliz.toml";
            if (!toml_file) {
                diags.report(Diagnostic::error("not-a-package", std::format("'{}' is a folder, but not a package", folder.string()))
                                 .because("a package folder has an eliz.toml in it")
                                 .suggest(std::format("make it one with: cd {} && eliz init", folder.string())));
                return std::nullopt;
            }
        } else {
            // eliz build: the package this folder is in
            toml_file = find_package_file(std::filesystem::current_path());
            if (!toml_file) {
                report_no_input(diags);
                return std::nullopt;
            }
        }

        const auto package = load_package(*toml_file, diags);
        if (!package) {
            diags.flush();
            diags.print_summary();
            return std::nullopt;
        }
        diags.flush(); // warnings about eliz.toml come before the code's
        return with_package_inputs(options, *package);
    }

    int compile(const Options &options, Diagnostics &diags) {
        diags.set_highlighter(highlight_line);

        Loader loader(options, diags);
        for (const auto &input : options.inputs) {
            if (!loader.load(input)) {
                diags.flush();
                return 1;
            }
        }
        if (options.prelude && !loader.load_prelude()) {
            diags.flush();
            diags.print_summary();
            return 1;
        }

        // Only files that parsed cleanly are checked: half-parsed code gives bogus errors. An
        // import of one that didn't is left out, like one that couldn't be found.
        std::vector<sema::SourceUnit> units;
        for (const LoadedFile &file : loader.files()) {
            if (!file.parsed_cleanly) continue;
            sema::SourceUnit unit{.ast = &file.ast, .is_prelude = file.is_prelude};
            for (const LoadedFile *imported : file.imports) {
                const bool usable = imported && imported->parsed_cleanly;
                unit.imports.push_back(usable ? &imported->ast : nullptr);
            }
            units.push_back(std::move(unit));
        }
        sema::Checker checker(diags);
        checker.check(units);
        diags.flush(); // every file's messages, grouped by file and numbered together

        // generate LLVM IR
        // write the object file
        // link

        diags.print_summary();
        if (diags.has_errors()) return 1;
        return 0;
    }
} // namespace eliz

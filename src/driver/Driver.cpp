#include "driver/Driver.h"
#include "driver/NewPackage.h"
#include "driver/Package.h"
#include "driver/Loader.h"
#include "driver/SourceFile.h"
#include "driver/Toolchain.h"
#include "ast/Dump.h"
#include "parser/Parser.h"
#include "sema/Checker.h"
#include "codegen/CodeGen.h"
#include "codegen/Target.h"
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
#include <llvm/IR/Verifier.h>
#include <llvm/Support/FileSystem.h>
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
                return build_and_run(*build, diags);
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
            console::print(Stream::Err, console::colourise(std::format("building {} {} ({})\n", package.name, package.version,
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

    namespace {
        // eliz build main.elz makes main, or main.exe on Windows; -o picks another name
        std::filesystem::path default_executable(const Options &options) {
            if (!options.output.empty()) return options.output;
            std::filesystem::path name = std::filesystem::path(options.inputs.front()).stem();
#ifdef _WIN32
            name += ".exe";
#endif
            return name;
        }

        std::optional<std::filesystem::path> temporary_file(std::string_view extension, Diagnostics &diags) {
            llvm::SmallString<128> path;
            if (const auto error = llvm::sys::fs::createTemporaryFile("eliz", extension, path)) {
                diags.error("no-temporary-file", std::format("couldn't make a temporary file: {}", error.message()));
                return std::nullopt;
            }
            return std::filesystem::path(path.str().str());
        }

        const ast::FunctionDecl *find_main(const ast::File &file) {
            for (const auto &decl : file.decls) {
                const auto *function = ast::as<ast::FunctionDecl>(decl.get());
                if (function && function->name == "main") return function;
            }
            return nullptr;
        }

        // The checked program as machine code, linked into an executable
        bool generate_executable(const sema::Checker &checker, std::span<const sema::SourceUnit> units,
                                 const ast::File &entry, const ast::File *runtime, const Options &options, const std::filesystem::path &executable,
                                 Diagnostics &diags) {
            const auto target = codegen::host_target(diags, options.optimise);
            if (!target) return false;

            llvm::LLVMContext context;
            codegen::CodeGen codegen(context, target->createDataLayout(), checker, diags);
            const auto module = codegen.generate(units, entry, runtime);
            module->setTargetTriple(target->getTargetTriple());
            diags.flush();
            if (diags.has_errors()) return false;

            if (options.dump_ir) module->print(llvm::outs(), nullptr);
            // a broken module is the compiler's fault, not the program's
            std::string problems;
            llvm::raw_string_ostream problem_stream(problems);
            if (llvm::verifyModule(*module, &problem_stream)) {
                diags.report(Diagnostic::error("internal", "the compiler made broken code")
                                 .because(problems)
                                 .suggest("this is a bug in eliz: please report it with the file that caused it"));
                return false;
            }

            codegen::optimise(*module, *target, options.optimise);

            std::error_code ignored; // if it can't be made, the linker says so
            if (executable.has_parent_path()) std::filesystem::create_directories(executable.parent_path(), ignored);

            const auto object = temporary_file("o", diags);
            if (!object) return false;
            const bool written = codegen::write_object(*module, *target, *object, diags);
            const bool linked = written && link(LinkJob{.objects = {*object}, .output = executable}, diags) == 0;
            std::filesystem::remove(*object);
            return linked;
        }

        // Checks the program, and builds it when there's a main to start from. Nullopt when it
        // doesn't check out or couldn't be built, or there was nothing to build.
        std::optional<std::filesystem::path> check_and_build(const Options &options, Diagnostics &diags,
                                                             std::optional<std::filesystem::path> executable) {
            diags.set_highlighter(highlight_line);

            Loader loader(options, diags);
            for (const auto &input : options.inputs) {
                if (!loader.load(input)) {
                    diags.flush();
                    return std::nullopt;
                }
            }
            if (options.prelude && !loader.load_prelude()) {
                diags.flush();
                diags.print_summary();
                return std::nullopt;
            }
            const LoadedFile *runtime = loader.load_runtime();
            if (!runtime) {
                diags.flush();
                diags.print_summary();
                return std::nullopt;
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

            const LoadedFile &entry = loader.files().front();
            std::optional<std::filesystem::path> built;
            if (!diags.has_errors()) {
                const bool running = executable.has_value(); // eliz run builds to a temporary file
                if (!find_main(entry.ast) && running) {
                    diags.report(Diagnostic::error("no-main", std::format("'{}' has no main function to run", options.inputs.front()))
                                     .because("a program starts at main")
                                     .suggest("add funct main() { ... }, or check it with eliz build"));
                } else if (!find_main(entry.ast)) {
                    // a library: there's nothing to run, so checking it is all there is to do
                    console::print(Stream::Err, console::colourise("no main function, so it was only checked\n", Colour::BrightBlack));
                } else {
                    if (!executable) executable = default_executable(options);
                    const ast::File *runtime_ast = runtime->parsed_cleanly ? &runtime->ast : nullptr;
                    if (generate_executable(checker, units, entry.ast, runtime_ast, options, *executable, diags)) built = executable;
                }
            }

            diags.flush();
            diags.print_summary();
            return built;
        }
    } // namespace

    int compile(const Options &options, Diagnostics &diags) {
        check_and_build(options, diags, std::nullopt);
        return diags.has_errors() ? 1 : 0;
    }

    // Built into a temporary file, run, then removed: eliz run leaves nothing behind
    int build_and_run(const Options &options, Diagnostics &diags) {
        const auto temporary = temporary_file("exe", diags);
        if (!temporary) return 1;
        const auto program = check_and_build(options, diags, temporary);
        if (!program) {
            std::filesystem::remove(*temporary);
            return 1;
        }
        const int exit_code = run_program(*program, options.program_args);
        std::filesystem::remove(*program);
        return exit_code;
    }
} // namespace eliz

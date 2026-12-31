#include "driver/Options.h"
#include <algorithm>
#include "support/Console.h"
#include "support/String.h"
#include <filesystem>
#include <iostream>
#include <llvm/Config/llvm-config.h>
#include <map>
#include <print>

namespace eliz {
    std::optional<Options> parse_options(std::span<char *const> args, Diagnostics &diags) {
        Options options;

        struct {
            bool help = false;
            bool version = false;
        } flags;
        std::string command_str;

        for (auto i = args.begin(); i != args.end(); i++) {
            auto arg = eliz::to_lower(*i);
            auto source_arg = *i;
            if (arg.starts_with("--")) {
                arg = arg.substr(2); // skips the "--"
                if (arg == "help") {
                    flags.help = true;
                } else if (arg == "version") {
                    flags.version = true;
                } else if (arg == "dump-tokens") {
                    options.dump_tokens = true;
                } else if (arg == "dump-ast") {
                    options.dump_ast = true;
                } else if (arg == "dump-ir") {
                    options.dump_ir = true;
                } else if (arg == "lib-path") {
                    if (std::next(i) == args.end()) {
                        diags.error("missing-value", "--lib-path needs a folder after it");
                        return std::nullopt;
                    }
                    ++i;
                    options.library_paths.push_back(*i);
                } else if (arg == "release") {
                    options.optimise = 2;
                } else if (arg == "no-prelude") {
                    options.prelude = false;
                } else if (arg == "check") {
                    options.check_only = true;
                } else if (arg == "lib") {
                    options.library = true;
                } else if (arg == "ascii") {
                    console::force_ascii(); // right away: warnings about later flags are drawn too
                } else if (arg == "") {
                    // Program args
                    options.program_args.insert(options.program_args.end(), std::next(i), args.end());
                    break;
                } else {
                    diags.warning("unknown-flag", std::format("Unknown flag '{}'", source_arg));
                }
            } else if (std::string_view(source_arg).starts_with("-O")) {
                // before -o, which arg already looks like in lower case
                const std::string_view level = std::string_view(source_arg).substr(2);
                if (level.empty()) options.optimise = 2;
                else if (level.size() == 1 && level[0] >= '0' && level[0] <= '3') options.optimise = static_cast<unsigned>(level[0] - '0');
                else diags.warning("unknown-flag", std::format("Unknown flag '{}'", source_arg));
            } else if (arg == "-o") {
                if (std::next(i) == args.end()) {
                    diags.error("missing-value", "-o needs a file name after it");
                    return std::nullopt;
                }
                ++i;
                options.output = *i;
            } else if (arg.starts_with("-")) {
                diags.warning("unknown-flag", std::format("Unknown flag '{}'", source_arg));
            } else {

                if (options.command == Command::None) {
                    command_str = arg;
                    if (arg == "build") {
                        options.command = Command::Build;
                        continue;
                    } else if (arg == "run") {
                        options.command = Command::Run;
                    } else if (arg == "new") {
                        options.command = Command::New;
                    } else if (arg == "init") {
                        options.command = Command::Init;
                    } else if (arg == "fmt") {
                        options.command = Command::Format;
                    } else if (arg == "lsp") {
                        options.command = Command::Lsp;
                    } else if (arg == "help") {
                        options.command = Command::Help;
                    } else {
                        diags.error("unknown-command", std::format("Unknown command: '{}'", source_arg));
                        return std::nullopt;
                    }
                } else {
                    options.inputs.push_back(*i);
                }
            }
        };

        if (options.command == Command::Help && !options.inputs.empty()) {
            options.help_topic = options.inputs[0];
        }

        if (flags.help) {
            options.command = Command::Help;
            options.help_topic = command_str;
        }

        if (flags.version) {
            options.command = Command::Version;
        }

        return options;
    }

    namespace {
        struct CommandHelp {
            std::string_view name;
            std::string_view usage;
            std::string_view text;
        };

        struct FlagHelp {
            std::string_view name; // with its value, as typed: -o <file>
            std::string_view text;
            std::vector<std::string_view> commands; // the commands it's for; empty means all
        };

        // in the order people need them
        const std::vector<CommandHelp> command_help{
            {"build", "eliz build [file or folder] [flags]", "Check a file or package and compile it into a program"},
            {"run", "eliz run [file or folder] [flags] [-- program arguments]", "Build it, then run it; what comes after -- goes to the program"},
            {"new", "eliz new <name> [--lib]", "Make a package in a new folder"},
            {"init", "eliz init [--lib]", "Make the current folder a package"},
            {"fmt", "eliz fmt [files or folders] [--check]", "Put files in Eliz's one style; the package's files when none are given"},
            {"lsp", "eliz lsp", "Answer an editor over stdin and stdout, as a language server"},
            {"help", "eliz help [command]", "Show help, or a command's help"},
        };

        const std::vector<FlagHelp> flag_help{
            {"-o <file>", "Where the program goes (default: the file's name, or the package's output)", {"build"}},
            {"-O, --release", "Optimise the program; -O0 to -O3 pick how much (-O is -O2)", {"build", "run"}},
            {"--lib", "Make a library instead of an app", {"new", "init"}},
            {"--check", "Change nothing; list the files that aren't formatted, and fail if there are any", {"fmt"}},
            {"--lib-path <dir>", "Another folder to look for imports such as \"esl/io\" in", {"build", "run"}},
            {"--no-prelude", "Leave out the prelude, which gives print and println without an import", {"build", "run"}},
            {"--ascii", "Draw messages with plain ASCII, for terminals without Unicode", {}},
            {"--dump-tokens", "Print each file's tokens", {"build", "run"}},
            {"--dump-ast", "Print each file's syntax tree", {"build", "run"}},
            {"--dump-ir", "Print the LLVM IR before it's compiled", {"build", "run"}},
            {"--version", "Show the versions of eliz and LLVM", {}},
            {"--help", "Show this", {}},
        };

        std::string flag_lines(std::string_view command) {
            std::string lines;
            for (const auto &flag : flag_help) {
                const bool applies = command.empty() || flag.commands.empty() || std::ranges::contains(flag.commands, command);
                if (applies) lines += std::format("  {:<18} {}\n", flag.name, flag.text);
            }
            return lines;
        }
    } // namespace

    int print_help(std::string_view command, Diagnostics &diags) {
        if (command.empty()) {
            std::string text = "Usage: eliz <command> [file or folder] [flags]\n\nCommands:\n";
            for (const auto &help : command_help) text += std::format("  {:<8} {}\n", help.name, help.text);
            text += "\nFlags:\n" + flag_lines("");
            text += "\nWith no file, build and run use the package the current folder is in.\n";
            console::print(text);
            return 0;
        }

        const auto found = std::ranges::find(command_help, command, &CommandHelp::name);
        if (found == command_help.end()) {
            diags.error("unknown-command", std::format("There's no command '{}' to show help for", command));
            return 1;
        }
        console::print(std::format("{}\n\nUsage: {}\n\nFlags:\n{}", found->text, found->usage, flag_lines(command)));
        return 0;
    }
} // namespace eliz

#include "driver/Driver.h"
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
                if (options.inputs.empty()) {
                    diags.error("no-input", "Source file(s) not specified");
                    return 1;
                }
                
                return compile(options, diags);
            }
            case Command::Run: {
                diags.error("not-supported", "'run' command not supported yet");
                return 1;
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

    int compile(const Options &options, Diagnostics &diags) {
        // read the files
        std::deque<SourceFile> file_contents;
        diags.set_highlighter(highlight_line);

        for (const auto &f : options.inputs) {
            if (!std::filesystem::exists(f)) {
                diags.error("file-not-found", std::format("No such file: '{}'", f));
                return 1;
            }

            if (!std::filesystem::is_regular_file(f)) {
                diags.error("not-a-file", std::format("'{}' is not a regular file", f));
                return 1;
            }
            auto &file = file_contents.emplace_back(SourceFile{.path = f, .name = f, .text = eliz::read_file(f)});
            diags.add_source(file.name, file.text);
            const auto errors_before = diags.error_count();
            // lex
            eliz::Lexer lexer(file.text, file.name, diags);
            auto tokens = lexer.tokenise();
            if (options.dump_tokens) {
                std::for_each(tokens.begin(), tokens.end(), [&](eliz::Token t) {
                    eliz::console::print(std::format("Tk ({}:{}:{}): {}     [{}]\n", t.location.file, t.location.line,
                                                     t.location.column, t.text, eliz::to_string(t.kind)),
                                         eliz::Colour::Blue);
                });
            }
            // parse
            eliz::Parser parser(tokens, diags);
            const auto ast = parser.parse_file();
            diags.flush(); // this file's lexer and parser messages, in source order
            if (options.dump_ast) ast::dump(ast, file.name);
            // check: only a file that parsed cleanly, or half-parsed code causes bogus errors
            if (diags.error_count() == errors_before) {
                sema::Checker checker(diags);
                checker.check(ast);
                diags.flush();
            }
            // generate LLVM IR
            // write the object file
            // link
        }

        diags.print_summary();
        if (diags.has_errors()) return 1;

        return 0;
    }
} // namespace eliz

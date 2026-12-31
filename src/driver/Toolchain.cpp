#include "driver/Toolchain.h"
#include <format>
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/Program.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>

namespace eliz {
    // Linking is left to a C compiler: it knows where the system's C library and start-up
    // files are on each platform. LLVM's own clang comes first, then whatever is on PATH.
    std::optional<std::filesystem::path> find_linker() {
        const std::filesystem::path llvm_clang = std::filesystem::path(ELIZ_LLVM_BIN_DIR) / "clang";
        if (std::filesystem::exists(llvm_clang)) return llvm_clang;
        for (const char *name : {"cc", "clang", "gcc"}) {
            if (auto found = llvm::sys::findProgramByName(name)) return std::filesystem::path(*found);
        }
        return std::nullopt;
    }

    int link(const LinkJob &job, Diagnostics &diags) {
        const auto linker = find_linker();
        if (!linker) {
            diags.report(Diagnostic::error("no-linker", "there's no C compiler to link the program with")
                             .because("eliz uses one to find the system's C library")
                             .suggest("install clang or gcc, and make sure it's on PATH"));
            return 1;
        }

        std::vector<std::string> args{linker->string()};
        for (const auto &object : job.objects) args.push_back(object.string());
        args.push_back("-o");
        args.push_back(job.output.string());
        for (const auto &library : job.libraries) args.push_back(library);
        // the maths functions are in their own library on Linux; elsewhere they're in the C library
        if (llvm::Triple(llvm::sys::getProcessTriple()).isOSLinux()) args.push_back("-lm");

        const std::vector<llvm::StringRef> arg_refs(args.begin(), args.end());
        std::string error;
        const int result = llvm::sys::ExecuteAndWait(args[0], arg_refs, std::nullopt, {}, 0, 0, &error);
        if (result != 0) {
            const std::string why = error.empty() ? std::format("{} stopped with exit code {}", args[0], result) : error;
            diags.report(Diagnostic::error("link-failed", "the program couldn't be linked").because(why));
            return 1;
        }
        return 0;
    }

    int run_program(const std::filesystem::path &program, std::span<const std::string> args) {
        std::vector<std::string> all{program.string()};
        all.insert(all.end(), args.begin(), args.end());
        const std::vector<llvm::StringRef> arg_refs(all.begin(), all.end());
        // the program shares this terminal: its output and input go straight through
        return llvm::sys::ExecuteAndWait(all[0], arg_refs);
    }
} // namespace eliz

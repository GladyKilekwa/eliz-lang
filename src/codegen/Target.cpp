#include "codegen/Target.h"
#include <format>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>

namespace eliz::codegen {
    std::unique_ptr<llvm::TargetMachine> host_target(Diagnostics &diags) {
        // LLVM can compile for many machines; only the one we're on is set up
        llvm::InitializeNativeTarget();
        llvm::InitializeNativeTargetAsmPrinter();

        const llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
        std::string error;
        const llvm::Target *target = llvm::TargetRegistry::lookupTarget(triple, error);
        if (!target) {
            diags.error("no-target", std::format("LLVM can't compile for this machine ({}): {}", triple.str(), error));
            return nullptr;
        }

        const llvm::TargetOptions options;
        // position independent, which macOS and most Linux systems want for programs
        return std::unique_ptr<llvm::TargetMachine>(
            target->createTargetMachine(triple, "generic", "", options, llvm::Reloc::PIC_));
    }

    bool write_object(llvm::Module &module, llvm::TargetMachine &target, const std::filesystem::path &output,
                      Diagnostics &diags) {
        std::error_code error;
        llvm::raw_fd_ostream out(output.string(), error, llvm::sys::fs::OF_None);
        if (error) {
            diags.error("cant-write", std::format("couldn't write '{}': {}", output.string(), error.message()));
            return false;
        }

        // the "legacy" pass manager is still the one that writes machine code
        llvm::legacy::PassManager passes;
        if (target.addPassesToEmitFile(passes, out, nullptr, llvm::CodeGenFileType::ObjectFile)) {
            diags.error("cant-write", "LLVM can't write object files for this machine");
            return false;
        }
        passes.run(module);
        out.flush();
        return true;
    }
} // namespace eliz::codegen

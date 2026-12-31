#pragma once

#include "support/Diagnostic.h"
#include <filesystem>
#include <llvm/IR/Module.h>
#include <llvm/Target/TargetMachine.h>
#include <memory>

namespace eliz::codegen {
    // The machine to compile for: the one running the compiler, for now. Null, with an error,
    // if LLVM doesn't support it.
    std::unique_ptr<llvm::TargetMachine> host_target(Diagnostics &diags);

    // Writes the module as an object file (.o, or .obj on Windows), for the linker. False, with
    // an error, if it couldn't.
    bool write_object(llvm::Module &module, llvm::TargetMachine &target, const std::filesystem::path &output,
                      Diagnostics &diags);
} // namespace eliz::codegen

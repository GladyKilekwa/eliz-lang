#pragma once

#include "driver/Options.h"
#include "support/Diagnostic.h"

namespace eliz {
    int run(const Options &options, Diagnostics &diags); // picks what to do from options.command
    int compile(const Options &options, Diagnostics &diags);       // eliz build
    int build_and_run(const Options &options, Diagnostics &diags); // eliz run: the program's exit code

    // What to build: the files given, the package folder given, or the package the current folder
    // is in. Nullopt, with errors, when it's none of those.
    std::optional<Options> with_package(const Options &options, Diagnostics &diags);
} // namespace eliz

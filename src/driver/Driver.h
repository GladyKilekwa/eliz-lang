#pragma once

#include "driver/Options.h"
#include "support/Diagnostic.h"

namespace eliz {
    int run(const Options &options, Diagnostics &diags); // picks what to do from options.command
    int compile(const Options &options, Diagnostics &diags);
} // namespace eliz

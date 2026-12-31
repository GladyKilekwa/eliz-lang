#pragma once

#include "driver/Options.h"
#include "support/Diagnostic.h"

namespace eliz {
    // eliz fmt: puts the files given, or the package's, in Eliz's one style
    int format_files(const Options &options, Diagnostics &diags);
} // namespace eliz

#pragma once

#include "driver/Package.h"
#include "support/Diagnostic.h"
#include <filesystem>
#include <string_view>

namespace eliz {
    // eliz new hello: a folder with eliz.toml, src/main.elz, .gitignore and README.md
    int new_package(std::string_view name, PackageKind kind, Diagnostics &diags);

    // eliz init: the same files in a folder that already exists, named after the folder.
    // Files already there are kept.
    int init_package(const std::filesystem::path &folder, PackageKind kind, Diagnostics &diags);
} // namespace eliz

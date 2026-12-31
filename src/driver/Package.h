#pragma once

#include "support/Diagnostic.h"
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace eliz {
    enum class PackageKind { App, Library };

    // What an eliz.toml says, with defaults filled in and paths made full.
    struct Package {
        std::filesystem::path root; // the folder holding eliz.toml
        std::string name;
        std::string version;
        PackageKind kind = PackageKind::App;
        std::filesystem::path entry;  // the file to build
        std::filesystem::path output; // what to build it into
        bool prelude = true;
    };

    // letters, digits, - and _, starting with a letter
    bool is_valid_package_name(std::string_view name);

    // The eliz.toml in start or the nearest folder above it.
    std::optional<std::filesystem::path> find_package_file(const std::filesystem::path &start);

    // Nullopt, with errors pointing into the file, if it's not a valid package.
    std::optional<Package> load_package(const std::filesystem::path &toml_file, Diagnostics &diags);
} // namespace eliz

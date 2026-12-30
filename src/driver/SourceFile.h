#pragma once

#include <filesystem>
#include <string>

namespace eliz {
    // Tokens and SourceLocations are views into name and text, so a SourceFile must not
    // move while they exist: moving a short std::string copies its characters elsewhere.
    struct SourceFile {
        std::filesystem::path path;
        std::string name;
        std::string text;
    };
} // namespace eliz

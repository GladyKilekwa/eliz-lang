#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace eliz {
    std::string read_file(std::filesystem::path path);

    // The folder the eliz binary is in, where its lib/ is
    std::filesystem::path executable_folder();
}
#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace eliz {
    std::string read_file(std::filesystem::path path);
}
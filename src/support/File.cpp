#include "File.h"

namespace eliz {
    std::string read_file(std::filesystem::path path) {
        std::ifstream ifs(path);
        return std::string(std::istreambuf_iterator<char>{ifs}, {});
    }
} // namespace eliz
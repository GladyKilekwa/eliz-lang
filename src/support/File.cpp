#include "File.h"
#include <llvm/Support/FileSystem.h>

namespace eliz {
    std::string read_file(std::filesystem::path path) {
        std::ifstream ifs(path);
        return std::string(std::istreambuf_iterator<char>{ifs}, {});
    }

    std::filesystem::path executable_folder() {
        // LLVM finds the running binary on every platform; the address only has to be in it
        static int in_this_binary = 0;
        const std::string path = llvm::sys::fs::getMainExecutable(nullptr, &in_this_binary);
        return std::filesystem::path(path).parent_path();
    }
} // namespace eliz
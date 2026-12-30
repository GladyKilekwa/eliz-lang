#include "driver/Toolchain.h"

namespace eliz {
    std::optional<std::filesystem::path> find_linker() {
        return std::nullopt;
    }

    int link(const LinkJob &job, Diagnostics &diags) {
        return 0;
    }

    int run_program(const std::filesystem::path &program, std::span<const std::string> args) {
        return 0;
    }
} // namespace eliz

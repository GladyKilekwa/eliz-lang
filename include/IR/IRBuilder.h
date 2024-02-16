#pragma once

#include "Loc.h"

namespace eliz {
namespace IR {

    class Builder {
    private:
    
    public:

        Builder() {}
        ~Builder() = default;

        static void errLog(std::string message, Loc pos, std::optional<fs::path> filename = std::nullopt, std::optional<std::string> help = std::nullopt);
        static void warnLog(std::string message, Loc pos, std::optional<fs::path> filename = std::nullopt, std::optional<std::string> help = std::nullopt);
    };

} // namespace IR
} // namespace eliz

#pragma once

#include <algorithm>
#include <string>
#include <string_view>
namespace eliz {
    std::string to_lower(std::string_view text);

    // How many single-character edits turn a into b: an insert, a delete, a change, or swapping
    // two neighbours. "dz" -> "dx" is 1, "raduis" -> "radius" is 1.
    std::size_t edit_distance(std::string_view a, std::string_view b);
} // namespace eliz::string
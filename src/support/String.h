#pragma once

#include <algorithm>
#include <string>
#include <string_view>
namespace eliz {
    std::string to_lower(std::string_view text);

    // How many single-character edits turn a into b: an insert, a delete, a change, or swapping
    // two neighbours. "dz" -> "dx" is 1, "raduis" -> "radius" is 1.
    std::size_t edit_distance(std::string_view a, std::string_view b);

    // How many edits a misspelling of name may have and still get a "did you mean": about a third
    // of it and at least one ("dz" -> "dx"), but never all of it ("a" -> "b" is no hint).
    // 0 means don't suggest anything.
    std::size_t max_typo_distance(std::string_view name);
} // namespace eliz::string
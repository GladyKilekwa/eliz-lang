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

    // my_point and my-point become MyPoint, the way types are named
    std::string to_pascal_case(std::string_view text);

    // MyFile, my-file and HTTPClient become my_file and http_client, the way modules are named
    std::string to_snake_case(std::string_view text);

    bool is_pascal_case(std::string_view name); // starts with a capital, no _
    bool is_snake_case(std::string_view name);  // lowercase letters, digits and _
} // namespace eliz::string
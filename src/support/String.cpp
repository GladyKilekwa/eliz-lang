#include "String.h"

#include <algorithm>
#include <vector>

namespace eliz {
    std::string to_lower(std::string_view text) {
        std::string out(text);
        std::ranges::transform(out, out.begin(), [](unsigned char c) { return std::tolower(c); });
        return out;
    }

    std::size_t edit_distance(std::string_view a, std::string_view b) {
        // distance[i][j] is the distance between the first i characters of a and the first j of b
        std::vector<std::vector<std::size_t>> distance(a.size() + 1, std::vector<std::size_t>(b.size() + 1));
        for (std::size_t i = 0; i <= a.size(); ++i) distance[i][0] = i; // delete all i
        for (std::size_t j = 0; j <= b.size(); ++j) distance[0][j] = j; // insert all j

        for (std::size_t i = 1; i <= a.size(); ++i) {
            for (std::size_t j = 1; j <= b.size(); ++j) {
                const std::size_t change_cost = a[i - 1] == b[j - 1] ? 0 : 1;
                const std::size_t deleted = distance[i - 1][j] + 1;
                const std::size_t inserted = distance[i][j - 1] + 1;
                const std::size_t changed = distance[i - 1][j - 1] + change_cost;
                distance[i][j] = std::min({deleted, inserted, changed});

                const bool swapped = i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1];
                if (swapped) distance[i][j] = std::min(distance[i][j], distance[i - 2][j - 2] + 1);
            }
        }
        return distance[a.size()][b.size()];
    }

    std::size_t max_typo_distance(std::string_view name) {
        const std::size_t third = std::max<std::size_t>(1, name.size() / 3);
        if (third >= name.size()) return 0;
        return third;
    }
}
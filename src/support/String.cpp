#include "String.h"

#include <algorithm>
#include <cctype>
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

    std::string to_pascal_case(std::string_view text) {
        std::string result;
        bool start_of_word = true;
        for (const char c : text) {
            if (c == '-' || c == '_') {
                start_of_word = true;
                continue;
            }
            result += start_of_word ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
            start_of_word = false;
        }
        return result;
    }

    std::string to_snake_case(std::string_view text) {
        const auto is_upper = [](char c) { return std::isupper(static_cast<unsigned char>(c)) != 0; };
        const auto is_lower_or_digit = [](char c) {
            return std::islower(static_cast<unsigned char>(c)) != 0 || std::isdigit(static_cast<unsigned char>(c)) != 0;
        };

        std::string result;
        for (std::size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (c == '-') {
                result += '_';
                continue;
            }
            // a new word starts at a capital after a small letter (myFile), or at the last capital
            // of a run that's followed by a small letter (the C of HTTPClient)
            const bool after_small = i > 0 && is_lower_or_digit(text[i - 1]);
            const bool ends_run = i > 0 && is_upper(text[i - 1]) && i + 1 < text.size() && is_lower_or_digit(text[i + 1]);
            if (is_upper(c) && (after_small || ends_run) && !result.empty() && result.back() != '_') result += '_';
            result += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return result;
    }

    bool is_pascal_case(std::string_view name) {
        if (name.empty() || !std::isupper(static_cast<unsigned char>(name[0]))) return false;
        return name.find('_') == std::string_view::npos;
    }

    bool is_snake_case(std::string_view name) {
        if (name.empty() || !std::islower(static_cast<unsigned char>(name[0]))) return false;
        for (const char c : name) {
            const bool allowed = std::islower(static_cast<unsigned char>(c)) || std::isdigit(static_cast<unsigned char>(c)) || c == '_';
            if (!allowed) return false;
        }
        return true;
    }
}
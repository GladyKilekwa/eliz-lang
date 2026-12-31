#include "sema/Scope.h"
#include "support/String.h"

#include <algorithm>

namespace eliz::sema {
    const Symbol *Scope::declare(Symbol symbol) {
        const auto [position, inserted] = symbols_.try_emplace(symbol.name, symbol);
        if (inserted) return nullptr;
        return &position->second; // the earlier one, which stays
    }

    const Symbol *Scope::find(std::string_view name, bool *outside_lambda) const {
        bool crossed_edge = false;
        for (const Scope *scope = this; scope != nullptr; scope = scope->parent_) {
            const auto found = scope->symbols_.find(name);
            if (found != scope->symbols_.end()) {
                if (outside_lambda) *outside_lambda = crossed_edge;
                return &found->second;
            }
            if (scope->is_lambda_edge_) crossed_edge = true;
        }
        return nullptr;
    }

    const Symbol *Scope::find_here(std::string_view name) const {
        const auto found = symbols_.find(name);
        return found != symbols_.end() ? &found->second : nullptr;
    }

    // The closest name in this scope alone that's closer than best_distance, which it lowers.
    // A tie goes to the alphabetically first name: a hash map has no fixed order, and the message
    // shouldn't change from run to run.
    const Symbol *Scope::closest_in_this_scope(std::string_view name, const std::function<bool(const Symbol &)> &accept,
                                               std::size_t &best_distance) const {
        const Symbol *best = nullptr;
        std::size_t best_here_distance = best_distance;
        for (const auto &[candidate_name, symbol] : symbols_) {
            if (accept && !accept(symbol)) continue;
            const std::size_t distance = edit_distance(name, candidate_name);
            const bool closer = distance < best_here_distance;
            const bool same_but_earlier_alphabetically = best && distance == best_here_distance && candidate_name < best->name;
            if (closer || same_but_earlier_alphabetically) {
                best = &symbol;
                best_here_distance = distance;
            }
        }
        if (best) best_distance = best_here_distance;
        return best;
    }

    const Symbol *Scope::closest(std::string_view name, const std::function<bool(const Symbol &)> &accept) const {
        const std::size_t max_distance = max_typo_distance(name);
        if (max_distance == 0) return nullptr;

        // Inside out, and only a strictly closer name replaces the best, so on a tie the
        // innermost name wins.
        const Symbol *best = nullptr;
        std::size_t best_distance = max_distance + 1;
        for (const Scope *scope = this; scope != nullptr; scope = scope->parent_) {
            if (const Symbol *better = scope->closest_in_this_scope(name, accept, best_distance)) best = better;
        }
        return best;
    }

    const Symbol *Scope::closest_here(std::string_view name, const std::function<bool(const Symbol &)> &accept) const {
        const std::size_t max_distance = max_typo_distance(name);
        if (max_distance == 0) return nullptr;
        std::size_t best_distance = max_distance + 1;
        return closest_in_this_scope(name, accept, best_distance);
    }
} // namespace eliz::sema

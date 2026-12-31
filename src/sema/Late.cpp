// const label @str with no value: set once, later, on every path before it's read.
#include "sema/Checker.h"
#include <format>

namespace eliz::sema {
    void Checker::maybe_ran(const LateStates &before) {
        for (auto &[symbol, late] : late_) {
            const auto earlier = before.find(symbol);
            if (earlier != before.end() && earlier->second.state == Late::State::Unset && late.state == Late::State::Set)
                late.state = Late::State::Maybe;
        }
    }

    void Checker::merge_late(const LateStates &before, const std::vector<LateStates> &branches) {
        LateStates merged;
        for (const auto &[symbol, late] : before) { // only those still in scope after the branches
            Late result = late;
            bool first = true;
            for (const auto &branch : branches) {
                const Late &there = branch.at(symbol);
                if (first) {
                    result = there;
                    first = false;
                } else if (there.state != result.state) {
                    result.state = Late::State::Maybe;
                }
            }
            merged[symbol] = result;
        }
        late_ = std::move(merged);
    }

    bool Checker::check_late_assign(const ast::AssignStmt &assign) {
        const auto *name = ast::as<ast::NameExpr>(assign.target.get());
        if (!name || name->path.size() != 1 || assign.op != TokenKind::Eq) return false;
        const Symbol *symbol = scope_->find(name->path[0]);
        const auto found = symbol ? late_.find(symbol) : late_.end();
        if (found == late_.end()) return false;
        Late &late = found->second;

        facts_->expression_types[assign.target.get()] = symbol->type;
        const Type *value = check_expression(*assign.value, symbol->type);
        require(*assign.value, value, symbol->type, symbol->location);
        note_stored(*assign.value);

        if (late.state != Late::State::Unset) {
            const bool surely = late.state == Late::State::Set;
            diags_.report(Diagnostic::error("set-twice", std::format("'{}' {} set already, and a const is set once",
                                                                     symbol->name, surely ? "is" : "may be"))
                              .primary(assign.target->span)
                              .related(late.set_at, "set here")
                              .suggest(std::format("make it a var to change it: var {}", symbol->name)));
        } else if (body_.loop_depth > late.loop_depth) {
            diags_.report(Diagnostic::error("set-in-loop", std::format("'{}' would be set each time round the loop", symbol->name))
                              .primary(assign.target->span)
                              .related(symbol->location, "declared outside the loop")
                              .because("a const is set once")
                              .suggest("declare it inside the loop, or make it a var"));
        }
        late.state = Late::State::Set;
        late.set_at = assign.target->span;
        return true;
    }

    void Checker::check_late_read(const Symbol &symbol, const ast::NameExpr &name) {
        const auto found = late_.find(&symbol);
        if (found == late_.end() || found->second.state == Late::State::Set || found->second.reported) return;
        const bool never = found->second.state == Late::State::Unset;
        diags_.report(Diagnostic::error("not-set", std::format("'{}' {} set yet", symbol.name, never ? "isn't" : "might not be"))
                          .primary(name.location)
                          .related(symbol.location, "declared without a value here")
                          .because(never ? "it's only given its value further on" : "some ways here don't set it")
                          .suggest(never ? "set it before this" : "set it on every way through, or give it a value where it's declared"));
        found->second.reported = true;
    }
} // namespace eliz::sema

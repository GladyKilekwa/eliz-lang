// What lambdas take from the code around them: copies, made when the lambda is, or with &name,
// the variable itself.
#include "sema/Checker.h"
#include <algorithm>

namespace eliz::sema {
    bool Checker::declared_within(const Symbol &symbol, const Scope *edge) const {
        for (const Scope *scope = scope_; scope; scope = scope->parent()) {
            if (scope->declares(&symbol)) return true;
            if (scope == edge) return false;
        }
        return false;
    }

    // A name from beyond the innermost lambda: each lambda it's beyond takes it, so a lambda in
    // a lambda can pass it on
    const Type *Checker::capture(const Symbol &symbol, const ast::NameExpr &name) {
        if (lambdas_.empty()) return symbol.type;
        const auto &innermost = *lambdas_.back().lambda;
        const bool shared = std::ranges::any_of(innermost.shared, [&](const auto &s) { return s.name == symbol.name; });
        for (auto context = lambdas_.rbegin(); context != lambdas_.rend(); ++context) {
            if (declared_within(symbol, context->edge)) break;
            auto &taken = context->captures;
            if (std::ranges::none_of(taken, [&](const Capture &c) { return c.name == symbol.name; }))
                taken.push_back(Capture{.name = symbol.name, .type = symbol.type, .shared = shared});
            if (shared && symbol.variable) context->shared_variables.push_back(symbol.variable);
        }
        if (symbol.is_late && !body_.in_typeof) check_late_read(symbol, name);
        return symbol.type;
    }

    bool Checker::is_copied_capture(const ast::Expr &target) const {
        const auto *name = ast::as<ast::NameExpr>(&target);
        if (!name || name->path.size() != 1 || lambdas_.empty()) return false;
        bool outside = false;
        const Symbol *symbol = scope_->find(name->path[0], &outside);
        if (!symbol || !outside) return false;
        if (symbol->kind != Symbol::Kind::Variable && symbol->kind != Symbol::Kind::Parameter) return false;
        const auto &innermost = *lambdas_.back().lambda;
        return std::ranges::none_of(innermost.shared, [&](const auto &s) { return s.name == symbol->name; });
    }
} // namespace eliz::sema

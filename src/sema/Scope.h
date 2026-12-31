#pragma once

#include "ast/Decl.h"
#include "support/Diagnostic.h"
#include <functional>
#include <string_view>
#include <unordered_map>

namespace eliz::sema {
    struct Type;

    // Something a name can refer to.
    struct Symbol {
        enum class Kind { Variable, Parameter, Global, Function, Struct, Enum, Interface, Alias, TypeParameter };

        Kind kind;
        std::string_view name;
        SourceLocation location;           // where it was declared
        const ast::Decl *decl = nullptr; // the declaration, for top-level names
        const Type *type = nullptr;      // for variables and parameters; others get theirs from decl
        bool is_const = false;
        const ast::Variable *variable = nullptr; // for local variables, whose uses decide when a value moves
        bool is_loop_name = false;               // the i or x of a for loop
        bool is_element = false;                 // the x in `for x in list`: the list's own element, not a copy
        bool is_late = false;                    // const label @str: set once, after it's declared
        bool is_case_name = false;               // the c in `case Circle as c`: the switch's subject, not a copy
    };

    // The names declared in one block, function or file. Looking a name up tries this scope
    // first, then each enclosing scope outwards.
    class Scope {
    public:
        // is_lambda_edge: this is a lambda's outermost scope, and names found beyond it belong to
        // the code around the lambda
        explicit Scope(const Scope *parent = nullptr, bool is_lambda_edge = false)
            : parent_(parent), is_lambda_edge_(is_lambda_edge) {}

        // Returns the symbol already declared under this name in this scope, or null if the
        // name was free and symbol was added.
        const Symbol *declare(Symbol symbol);

        // Here or in an enclosing scope; null if none. outside_lambda, if given, is set to whether
        // the name was found beyond a lambda's edge.
        const Symbol *find(std::string_view name, bool *outside_lambda = nullptr) const;

        // The visible name most like name, for "did you mean". Null if none is close enough.
        // If accept is given, only symbols it says yes to are considered.
        const Symbol *closest(std::string_view name, const std::function<bool(const Symbol &)> &accept = {}) const;

        // Only this scope, not the ones around it: what a module itself declares
        const Symbol *find_here(std::string_view name) const;
        const Symbol *closest_here(std::string_view name, const std::function<bool(const Symbol &)> &accept = {}) const;

        const Scope *parent() const { return parent_; }
        bool declares(const Symbol *symbol) const { return symbol && find_here(symbol->name) == symbol; }

    private:
        const Symbol *closest_in_this_scope(std::string_view name, const std::function<bool(const Symbol &)> &accept,
                                            std::size_t &best_distance) const;

        const Scope *parent_;
        bool is_lambda_edge_;
        std::unordered_map<std::string_view, Symbol> symbols_;
    };
} // namespace eliz::sema

#pragma once

#include "support/Diagnostic.h"
#include <string_view>
#include <unordered_map>

namespace eliz::sema {
    // Something a name can refer to.
    struct Symbol {
        enum class Kind { Variable, Parameter, Global, Function, Struct, Interface, Alias };

        Kind kind;
        std::string_view name;
        SourceLocation location; // where it was declared
    };

    // The names declared in one block, function or file. Looking a name up tries this scope
    // first, then each enclosing scope outwards.
    class Scope {
    public:
        explicit Scope(const Scope *parent = nullptr) : parent_(parent) {}

        // Returns the symbol already declared under this name in this scope, or null if the
        // name was free and symbol was added.
        const Symbol *declare(Symbol symbol);

        const Symbol *find(std::string_view name) const; // here or in an enclosing scope; null if none

        // The visible name most like name, for "did you mean". Null if none is close enough.
        const Symbol *closest(std::string_view name) const;

        const Scope *parent() const { return parent_; }

    private:
        const Scope *parent_;
        std::unordered_map<std::string_view, Symbol> symbols_;
    };
} // namespace eliz::sema

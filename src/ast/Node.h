#pragma once

#include <memory>

namespace eliz::ast {
    template <typename T>
    using Ptr = std::unique_ptr<T>;

    // Casts by the node's kind, not dynamic_cast: some LLVM builds are made without RTTI.
    template <typename To, typename From>
    bool is(const From &node) {
        return node.kind == To::Kind;
    }

    template <typename To, typename From>
    To *as(From *node) {
        return node && is<To>(*node) ? static_cast<To *>(node) : nullptr;
    }

    template <typename To, typename From>
    const To *as(const From *node) {
        return node && is<To>(*node) ? static_cast<const To *>(node) : nullptr;
    }
} // namespace eliz::ast

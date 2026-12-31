#pragma once

#include "ast/Node.h"
#include "support/Diagnostic.h"
#include <cstdint>
#include <string_view>
#include <vector>

namespace eliz::ast {
    // A type as written in the source (@i32, @*Point, @[4]i32, @[]i32, @Pair<A, B>, @(i32, i32), @typeof(x)).
    struct TypeExpr {
        enum class Kind { Named, Pointer, Array, Slice, Tuple, Function, Typeof };

        const Kind kind;
        SourceLocation location;

        virtual ~TypeExpr() = default;

    protected:
        TypeExpr(Kind kind, SourceLocation location) : kind(kind), location(location) {}
    };

    struct NamedType : TypeExpr {
        static constexpr auto Kind = TypeExpr::Kind::Named;
        std::vector<std::string_view> path; // i32, or Geometry::Vec2
        std::vector<Ptr<TypeExpr>> generic_args;

        explicit NamedType(SourceLocation at) : TypeExpr(Kind, at) {}
    };

    struct PointerType : TypeExpr {
        static constexpr auto Kind = TypeExpr::Kind::Pointer;
        Ptr<TypeExpr> pointee;

        explicit PointerType(SourceLocation at) : TypeExpr(Kind, at) {}
    };

    struct ArrayType : TypeExpr {
        static constexpr auto Kind = TypeExpr::Kind::Array;
        std::uint64_t length = 0;
        Ptr<TypeExpr> element;

        explicit ArrayType(SourceLocation at) : TypeExpr(Kind, at) {}
    };

    struct SliceType : TypeExpr { // a pointer and a length
        static constexpr auto Kind = TypeExpr::Kind::Slice;
        Ptr<TypeExpr> element;

        explicit SliceType(SourceLocation at) : TypeExpr(Kind, at) {}
    };

    struct TupleType : TypeExpr {
        static constexpr auto Kind = TypeExpr::Kind::Tuple;
        std::vector<Ptr<TypeExpr>> elements;

        explicit TupleType(SourceLocation at) : TypeExpr(Kind, at) {}
    };

    struct FunctionType : TypeExpr { // funct(i32, i32) bool
        static constexpr auto Kind = TypeExpr::Kind::Function;
        std::vector<Ptr<TypeExpr>> params;
        Ptr<TypeExpr> result; // null means void

        explicit FunctionType(SourceLocation at) : TypeExpr(Kind, at) {}
    };
} // namespace eliz::ast

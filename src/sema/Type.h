#pragma once

#include "ast/Decl.h"
#include "support/Diagnostic.h"
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace eliz::sema {
    // A type as the checker understands it, unlike ast::TypeExpr, which is a type as written.
    // `@Point` in two places is two TypeExprs but one Type.
    struct Type {
        enum class Kind {
            Error, // given to anything that failed to check, so it causes no further errors
            Void,
            Bool,
            Integer,
            Float,
            Rune,
            Str,
            Pointer,
            Array,
            Slice,
            Tuple,
            Struct,
            Enum,
            Union,
            Null, // only as a part of a union: the nothing in @?i32, which is @i32 | null
            Function,
            TypeParameter, // the T of funct<T>, in its signature; checking a body uses the real type
            Interface,     // any struct that implements it, kept with a table of its functions
        };

        const Kind kind;

        virtual ~Type() = default;

    protected:
        explicit Type(Kind kind) : kind(kind) {}
    };

    // Error, Void, Bool, Rune and Str: nothing more to them than their kind.
    struct BasicType : Type {
        explicit BasicType(Kind kind) : Type(kind) {}
    };

    struct IntegerType : Type { // any width from 1 to 128 bits: i32, u8, also i24 or u7
        static constexpr auto Kind = Type::Kind::Integer;
        unsigned bits;
        bool is_signed;

        IntegerType(unsigned bits, bool is_signed) : Type(Kind), bits(bits), is_signed(is_signed) {}
    };

    struct FloatType : Type { // f32, f64
        static constexpr auto Kind = Type::Kind::Float;
        unsigned bits;

        explicit FloatType(unsigned bits) : Type(Kind), bits(bits) {}
    };

    struct PointerType : Type { // *T
        static constexpr auto Kind = Type::Kind::Pointer;
        const Type *pointee;

        explicit PointerType(const Type *pointee) : Type(Kind), pointee(pointee) {}
    };

    struct ArrayType : Type { // [4]T
        static constexpr auto Kind = Type::Kind::Array;
        const Type *element;
        std::uint64_t length;

        ArrayType(const Type *element, std::uint64_t length) : Type(Kind), element(element), length(length) {}
    };

    struct SliceType : Type { // []T
        static constexpr auto Kind = Type::Kind::Slice;
        const Type *element;

        explicit SliceType(const Type *element) : Type(Kind), element(element) {}
    };

    struct TupleType : Type { // (A, B)
        static constexpr auto Kind = Type::Kind::Tuple;
        std::vector<const Type *> elements;

        explicit TupleType(std::vector<const Type *> elements) : Type(Kind), elements(std::move(elements)) {}
    };

    struct FunctionType : Type {
        static constexpr auto Kind = Type::Kind::Function;
        std::vector<const Type *> params;
        const Type *result; // the void type when nothing is returned
        bool is_variadic;   // the last parameter is nums ...@i32: extra arguments become its []i32
        bool is_c_variadic; // a bare ... at the end, as in C's printf

        FunctionType(std::vector<const Type *> params, const Type *result, bool is_variadic, bool is_c_variadic)
            : Type(Kind), params(std::move(params)), result(result), is_variadic(is_variadic),
              is_c_variadic(is_c_variadic) {}
    };

    // One per struct declaration: two structs with the same fields are still different types.
    struct StructType : Type {
        struct Field {
            std::string_view name;
            const Type *type;
            bool is_pub;
            SourceLocation location;
        };

        static constexpr auto Kind = Type::Kind::Struct;
        const ast::StructDecl &decl;
        std::vector<const Type *> type_args; // i32 and f64 in Pair<i32, f64>; empty if it isn't generic
        std::vector<Field> fields; // filled in after the struct is created, once field types are known

        StructType(const ast::StructDecl &decl, std::vector<const Type *> type_args)
            : Type(Kind), decl(decl), type_args(std::move(type_args)) {}
    };

    // One per enum declaration. Each member is a number of the backing type, i32 unless written.
    struct EnumType : Type {
        struct Member {
            std::string_view name;
            std::uint64_t value; // the bits; a negative number is stored as its two's complement
            SourceLocation location;
        };

        static constexpr auto Kind = Type::Kind::Enum;
        const ast::EnumDecl &decl;
        const IntegerType *backing = nullptr; // filled in with the members
        std::vector<Member> members;

        const Member *find(std::string_view name) const {
            for (const auto &member : members)
                if (member.name == name) return &member;
            return nullptr;
        }

        explicit EnumType(const ast::EnumDecl &decl) : Type(Kind), decl(decl) {}
    };

    // Circle | Rect: a value that's one of its parts, with a tag saying which. The parts are kept
    // in one order, so Circle | Rect and Rect | Circle are the same type.
    struct UnionType : Type {
        static constexpr auto Kind = Type::Kind::Union;
        std::vector<const Type *> parts;  // never a union itself, never repeated, at least two
        std::vector<const Type *> errors; // the parts that are errors, from i32 fails ParseError; in parts' order

        // where a part is in parts, which is the number its tag holds; nullopt if it isn't one
        std::optional<std::size_t> index_of(const Type *part) const {
            for (std::size_t i = 0; i < parts.size(); ++i)
                if (parts[i] == part) return i;
            return std::nullopt;
        }

        bool is_error_part(const Type *part) const { return std::ranges::find(errors, part) != errors.end(); }

        UnionType(std::vector<const Type *> parts, std::vector<const Type *> errors)
            : Type(Kind), parts(std::move(parts)), errors(std::move(errors)) {}
    };

    // @Shape: a value of any type that implements Shape. Its methods are found at run time.
    struct InterfaceType : Type {
        static constexpr auto Kind = Type::Kind::Interface;
        const ast::InterfaceDecl &decl;

        explicit InterfaceType(const ast::InterfaceDecl &decl) : Type(Kind), decl(decl) {}
    };

    struct TypeParameterType : Type {
        static constexpr auto Kind = Type::Kind::TypeParameter;
        const ast::GenericParam &param;
        std::size_t index; // its place in the <...>

        TypeParameterType(const ast::GenericParam &param, std::size_t index) : Type(Kind), param(param), index(index) {}
    };

    // Creates and owns every type. Asking for the same type twice gives the same object back, so
    // two types are equal exactly when their pointers are: a == b, no deep comparison.
    class TypeContext {
    public:
        TypeContext();
        TypeContext(const TypeContext &) = delete; // every Type pointer points into this object
        TypeContext &operator=(const TypeContext &) = delete;

        const Type *error() const { return error_; }
        const Type *void_type() const { return void_; }
        const Type *bool_type() const { return bool_; }
        const Type *rune() const { return rune_; }
        const Type *str() const { return str_; }
        const Type *null_type() const { return null_; }

        // LLVM can't divide integers wider than this on most targets
        static constexpr unsigned max_integer_bits = 128;

        // A type that can be written by name alone: i32, u7, f64, bool, rune, str. Null for any
        // other name, including i0 or i200.
        const Type *builtin(std::string_view name);

        const IntegerType *integer(unsigned bits, bool is_signed); // bits must be 1 to max_integer_bits

        const PointerType *pointer_to(const Type *pointee);
        const ArrayType *array_of(const Type *element, std::uint64_t length);
        const SliceType *slice_of(const Type *element);
        const TupleType *tuple_of(std::vector<const Type *> elements);
        // Parts that are unions are opened up and repeats dropped; one part left is that part itself.
        // A part that's an error in a union inside stays an error.
        const Type *union_of(const std::vector<const Type *> &parts, const std::vector<const Type *> &errors = {});
        // @T fails E: T, with E's parts as errors
        const Type *failing(const Type *value, const Type *error);
        const Type *optional(const Type *value) { return union_of({value, null_}); } // @?T
        const FunctionType *function(std::vector<const Type *> params, const Type *result, bool is_variadic = false,
                                     bool is_c_variadic = false);
        StructType *new_struct(const ast::StructDecl &decl);
        EnumType *new_enum(const ast::EnumDecl &decl);
        const InterfaceType *interface(const ast::InterfaceDecl &decl);
        // Pair<i32, f64>: made once for each set of types. made is false when it already existed,
        // so its fields are filled in only the first time.
        StructType *struct_instance(const ast::StructDecl &decl, const std::vector<const Type *> &args, bool &made);
        const TypeParameterType *type_parameter(const ast::GenericParam &param, std::size_t index);

    private:
        // Takes ownership and hands back a plain pointer for the caller to keep.
        template <typename T>
        T *keep(std::unique_ptr<T> type) {
            T *raw = type.get();
            owned_.push_back(std::move(type));
            return raw;
        }

        std::vector<std::unique_ptr<Type>> owned_;

        const Type *error_;
        const Type *void_;
        const Type *bool_;
        const Type *rune_;
        const Type *str_;
        const Type *null_;
        std::map<std::string, const Type *, std::less<>> builtins_; // the named ones that aren't integers

        // what was already made, by what it was made from
        std::map<std::pair<unsigned, bool>, const IntegerType *> integers_;
        std::map<const Type *, const PointerType *> pointers_;
        std::map<const ast::InterfaceDecl *, const InterfaceType *> interfaces_;
        std::map<std::pair<const Type *, std::uint64_t>, const ArrayType *> arrays_;
        std::map<const Type *, const SliceType *> slices_;
        std::map<std::vector<const Type *>, const TupleType *> tuples_;
        std::map<std::pair<std::vector<const Type *>, std::vector<const Type *>>, const UnionType *> unions_;
        std::map<std::tuple<std::vector<const Type *>, const Type *, bool, bool>, const FunctionType *> functions_;
        std::map<std::pair<const ast::StructDecl *, std::vector<const Type *>>, StructType *> struct_instances_;
        std::map<const ast::GenericParam *, const TypeParameterType *> type_parameters_;
    };

    inline bool is_error(const Type *type) { return type->kind == Type::Kind::Error; }
    inline bool is_void(const Type *type) { return type->kind == Type::Kind::Void; }
    inline bool is_integer(const Type *type) { return type->kind == Type::Kind::Integer || type->kind == Type::Kind::Rune; }
    inline bool is_number(const Type *type) { return is_integer(type) || type->kind == Type::Kind::Float; }

    // The parts a value of this type can be: a union's parts, or just the type itself
    inline std::vector<const Type *> parts_of(const Type *type) {
        if (type->kind == Type::Kind::Union) return static_cast<const UnionType *>(type)->parts;
        return {type};
    }

    // The error parts of a type: none unless it's a union made with fails
    inline std::vector<const Type *> errors_of(const Type *type) {
        if (type->kind == Type::Kind::Union) return static_cast<const UnionType *>(type)->errors;
        return {};
    }

    // The width written in an integer type's name: 24 for "i24" or "u24", 0 for "i0", and the
    // largest number there is for one too big to read. Nullopt when the name isn't i or u followed
    // by a plain number without leading zeros.
    std::optional<std::uint64_t> written_integer_width(std::string_view name);

    // The type as you'd write it after @: i32, *u8, [4]i32, (i32, f64), Point.
    std::string to_string(const Type &type);
} // namespace eliz::sema

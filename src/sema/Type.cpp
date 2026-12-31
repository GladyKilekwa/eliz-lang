#include "sema/Type.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <limits>
#include <system_error>
#include <tuple>

namespace eliz::sema {
    TypeContext::TypeContext() {
        error_ = keep(std::make_unique<BasicType>(Type::Kind::Error));
        void_ = keep(std::make_unique<BasicType>(Type::Kind::Void));
        bool_ = keep(std::make_unique<BasicType>(Type::Kind::Bool));
        rune_ = keep(std::make_unique<BasicType>(Type::Kind::Rune));
        str_ = keep(std::make_unique<BasicType>(Type::Kind::Str));
        null_ = keep(std::make_unique<BasicType>(Type::Kind::Null));

        builtins_["bool"] = bool_;
        builtins_["rune"] = rune_;
        builtins_["str"] = str_;
        builtins_["f32"] = keep(std::make_unique<FloatType>(32));
        builtins_["f64"] = keep(std::make_unique<FloatType>(64));
    }

    std::optional<std::uint64_t> written_integer_width(std::string_view name) {
        if (name.size() < 2) return std::nullopt;
        if (name[0] != 'i' && name[0] != 'u') return std::nullopt;

        const std::string_view digits = name.substr(1);
        const bool leading_zero = digits.size() > 1 && digits[0] == '0'; // i032 isn't i32
        if (leading_zero) return std::nullopt;
        for (const char c : digits)
            if (c < '0' || c > '9') return std::nullopt;

        std::uint64_t width = 0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), width);
        if (error == std::errc::result_out_of_range) return std::numeric_limits<std::uint64_t>::max();
        return width;
    }

    const Type *TypeContext::builtin(std::string_view name) {
        const auto found = builtins_.find(name);
        if (found != builtins_.end()) return found->second;

        const auto width = written_integer_width(name);
        if (!width || *width == 0 || *width > max_integer_bits) return nullptr;
        const bool is_signed = name[0] == 'i';
        return integer(static_cast<unsigned>(*width), is_signed);
    }

    const IntegerType *TypeContext::integer(unsigned bits, bool is_signed) {
        const auto key = std::pair(bits, is_signed);
        const auto found = integers_.find(key);
        if (found != integers_.end()) return found->second;

        const IntegerType *made = keep(std::make_unique<IntegerType>(bits, is_signed));
        integers_[key] = made;
        return made;
    }

    // Each of these first looks for the type made from the same parts, and only makes a new one if
    // there is none yet.

    const PointerType *TypeContext::pointer_to(const Type *pointee) {
        const auto found = pointers_.find(pointee);
        if (found != pointers_.end()) return found->second;

        const PointerType *made = keep(std::make_unique<PointerType>(pointee));
        pointers_[pointee] = made;
        return made;
    }

    const ArrayType *TypeContext::array_of(const Type *element, std::uint64_t length) {
        const auto key = std::pair(element, length);
        const auto found = arrays_.find(key);
        if (found != arrays_.end()) return found->second;

        const ArrayType *made = keep(std::make_unique<ArrayType>(element, length));
        arrays_[key] = made;
        return made;
    }

    const SliceType *TypeContext::slice_of(const Type *element) {
        const auto found = slices_.find(element);
        if (found != slices_.end()) return found->second;

        const SliceType *made = keep(std::make_unique<SliceType>(element));
        slices_[element] = made;
        return made;
    }

    const TupleType *TypeContext::tuple_of(std::vector<const Type *> elements) {
        const auto found = tuples_.find(elements);
        if (found != tuples_.end()) return found->second;

        const TupleType *made = keep(std::make_unique<TupleType>(elements));
        tuples_[elements] = made;
        return made;
    }

    namespace {
        // The order a union's parts are kept in: by name, then by where they're declared, so it's
        // the same on every run, and two structs named Circle in different modules stay apart
        bool comes_before(const Type *a, const Type *b) {
            const std::string a_name = to_string(*a);
            const std::string b_name = to_string(*b);
            if (a_name != b_name) return a_name < b_name;
            const auto declared = [](const Type *type) -> SourceLocation {
                if (type->kind == Type::Kind::Struct) return static_cast<const StructType *>(type)->decl.location;
                if (type->kind == Type::Kind::Enum) return static_cast<const EnumType *>(type)->decl.location;
                return {};
            };
            const SourceLocation a_at = declared(a);
            const SourceLocation b_at = declared(b);
            return std::tie(a_at.file, a_at.line, a_at.column) < std::tie(b_at.file, b_at.line, b_at.column);
        }
    } // namespace

    const Type *TypeContext::union_of(const std::vector<const Type *> &parts, const std::vector<const Type *> &errors) {
        std::vector<const Type *> flat;
        std::vector<const Type *> flat_errors;
        const auto add = [](std::vector<const Type *> &to, const Type *part) {
            if (std::ranges::find(to, part) == to.end()) to.push_back(part);
        };
        for (const Type *part : parts) {
            for (const Type *inner : parts_of(part)) add(flat, inner);
            for (const Type *inner : errors_of(part)) add(flat_errors, inner);
        }
        for (const Type *error : errors) {
            for (const Type *inner : parts_of(error)) {
                add(flat, inner);
                add(flat_errors, inner);
            }
        }
        if (flat.size() == 1) return flat.front();
        std::ranges::sort(flat, comes_before);
        std::ranges::sort(flat_errors, comes_before);

        auto key = std::make_pair(flat, flat_errors);
        const auto found = unions_.find(key);
        if (found != unions_.end()) return found->second;
        const UnionType *made = keep(std::make_unique<UnionType>(flat, flat_errors));
        unions_[std::move(key)] = made;
        return made;
    }

    const Type *TypeContext::failing(const Type *value, const Type *error) {
        return union_of({value}, {error});
    }

    const FunctionType *TypeContext::function(std::vector<const Type *> params, const Type *result, bool is_variadic,
                                              bool is_c_variadic) {
        const auto key = std::tuple(params, result, is_variadic, is_c_variadic);
        const auto found = functions_.find(key);
        if (found != functions_.end()) return found->second;

        const FunctionType *made = keep(std::make_unique<FunctionType>(params, result, is_variadic, is_c_variadic));
        functions_[key] = made;
        return made;
    }

    StructType *TypeContext::new_struct(const ast::StructDecl &decl) {
        return keep(std::make_unique<StructType>(decl, std::vector<const Type *>{}));
    }

    const InterfaceType *TypeContext::interface(const ast::InterfaceDecl &decl) {
        auto &known = interfaces_[&decl];
        if (!known) known = keep(std::make_unique<InterfaceType>(decl));
        return known;
    }

    EnumType *TypeContext::new_enum(const ast::EnumDecl &decl) {
        return keep(std::make_unique<EnumType>(decl));
    }

    StructType *TypeContext::struct_instance(const ast::StructDecl &decl, const std::vector<const Type *> &args, bool &made) {
        const auto key = std::make_pair(&decl, args);
        made = false;
        if (const auto found = struct_instances_.find(key); found != struct_instances_.end()) return found->second;
        made = true;
        StructType *instance = keep(std::make_unique<StructType>(decl, args));
        struct_instances_[key] = instance;
        return instance;
    }

    const TypeParameterType *TypeContext::type_parameter(const ast::GenericParam &param, std::size_t index) {
        if (const auto found = type_parameters_.find(&param); found != type_parameters_.end()) return found->second;
        const TypeParameterType *made = keep(std::make_unique<TypeParameterType>(param, index));
        type_parameters_[&param] = made;
        return made;
    }

    namespace {
        std::string joined(const std::vector<const Type *> &types) {
            std::string out;
            for (std::size_t i = 0; i < types.size(); ++i) {
                if (i > 0) out += ", ";
                out += to_string(*types[i]);
            }
            return out;
        }
    } // namespace

    std::string to_string(const Type &type) {
        switch (type.kind) {
            case Type::Kind::Error: return "unknown";
            case Type::Kind::Void: return "void";
            case Type::Kind::Bool: return "bool";
            case Type::Kind::Rune: return "rune";
            case Type::Kind::Str: return "str";

            case Type::Kind::Integer: {
                const auto &integer = static_cast<const IntegerType &>(type);
                return std::format("{}{}", integer.is_signed ? 'i' : 'u', integer.bits);
            }
            case Type::Kind::Float:
                return std::format("f{}", static_cast<const FloatType &>(type).bits);
            case Type::Kind::Pointer:
                return "*" + to_string(*static_cast<const PointerType &>(type).pointee);
            case Type::Kind::Array: {
                const auto &array = static_cast<const ArrayType &>(type);
                return std::format("[{}]{}", array.length, to_string(*array.element));
            }
            case Type::Kind::Slice:
                return "[]" + to_string(*static_cast<const SliceType &>(type).element);
            case Type::Kind::Tuple:
                return "(" + joined(static_cast<const TupleType &>(type).elements) + ")";
            case Type::Kind::Null:
                return "null";
            case Type::Kind::Union: {
                // i32 | null reads better as ?i32
                // i32 | ParseError, with ParseError an error, is i32 fails ParseError
                const auto &whole = static_cast<const UnionType &>(type);
                const auto &parts = whole.parts;
                bool has_null = false;
                std::size_t values = 0;
                std::string text;
                std::string errors;
                for (const Type *part : parts) {
                    if (whole.is_error_part(part)) {
                        errors += (errors.empty() ? "" : " | ") + to_string(*part);
                    } else if (part->kind == Type::Kind::Null) {
                        has_null = true;
                    } else if (part->kind != Type::Kind::Void) {
                        text += (text.empty() ? "" : " | ") + to_string(*part);
                        ++values;
                    }
                }
                if (has_null) text = values == 1 ? "?" + text : "?(" + text + ")";
                if (errors.empty()) return text;
                return text.empty() ? "fails " + errors : text + " fails " + errors;
            }
            case Type::Kind::Enum:
                return std::string(static_cast<const EnumType &>(type).decl.name);
            case Type::Kind::Interface:
                return std::string(static_cast<const InterfaceType &>(type).decl.name);
            case Type::Kind::Struct: {
                const auto &structure = static_cast<const StructType &>(type);
                if (structure.type_args.empty()) return std::string(structure.decl.name);
                return std::format("{}<{}>", structure.decl.name, joined(structure.type_args));
            }
            case Type::Kind::TypeParameter:
                return std::string(static_cast<const TypeParameterType &>(type).param.name);
            case Type::Kind::Function: {
                const auto &function = static_cast<const FunctionType &>(type);
                std::string out = "funct(";
                for (std::size_t i = 0; i < function.params.size(); ++i) {
                    if (i > 0) out += ", ";
                    const bool is_rest = function.is_variadic && i == function.params.size() - 1;
                    if (is_rest) // written ...i32, held as []i32
                        out += "..." + to_string(*static_cast<const SliceType *>(function.params[i])->element);
                    else
                        out += to_string(*function.params[i]);
                }
                if (function.is_c_variadic) out += function.params.empty() ? "..." : ", ...";
                out += ")";
                if (function.result->kind != Type::Kind::Void) out += " " + to_string(*function.result);
                return out;
            }
        }
        return "unknown";
    }
} // namespace eliz::sema

#pragma once

namespace eliz {
namespace IR {

    enum class TypeKind {
        UNKNOWN_TYPE,
        INTEGER_TYPE,
        STRUCT_TYPE,
        TUPLE_TYPE,
        GENERIC_TYPE
    };

    class Type {
    protected:
        TypeKind m_kind;

    public:
        Type(): m_kind(TypeKind::UNKNOWN_TYPE) {}
        virtual ~Type() {}

        inline auto getKind() -> TypeKind {
            return m_kind;
        }

        virtual auto toLLVM() -> llvm::Type* {
            throw Exception(ExceptionType::UNHANDLED_EXCEPTION, Exception::ERR, "Undefined `toLLVM` for type ("+std::to_string((int) m_kind)+")", "Type.h", __LINE__);
            return nullptr;
        }
    };
    
    class IntegerType;
    class PointerType;
    class ArrayType;
    class StructType;
    class TupleType;
    class GenericType;

    template<typename T>
    auto getRealType(Type *ty) -> T* {
        return static_cast<T*>(ty);
    }

} // namespace IR    
} // namespace eliz

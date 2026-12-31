#include "codegen/Types.h"
#include <algorithm>

namespace eliz::codegen {
    llvm::Type *TypeLowering::lower(const sema::Type &type) {
        if (const auto known = lowered_.find(&type); known != lowered_.end()) return known->second;

        llvm::Type *result = nullptr;
        switch (type.kind) {
            case sema::Type::Kind::Error:
            case sema::Type::Kind::TypeParameter: // only in generic signatures, which aren't generated
                result = llvm::Type::getInt8Ty(context_); // never reached: code with errors isn't generated
                break;
            case sema::Type::Kind::Void:
                result = llvm::Type::getVoidTy(context_);
                break;
            case sema::Type::Kind::Bool:
                result = llvm::Type::getInt1Ty(context_);
                break;
            case sema::Type::Kind::Integer:
                result = llvm::Type::getIntNTy(context_, static_cast<const sema::IntegerType &>(type).bits);
                break;
            case sema::Type::Kind::Rune:
                result = llvm::Type::getInt32Ty(context_);
                break;
            case sema::Type::Kind::Enum:
                result = lower(*static_cast<const sema::EnumType &>(type).backing);
                break;
            case sema::Type::Kind::Float: {
                const bool is_double = static_cast<const sema::FloatType &>(type).bits == 64;
                result = is_double ? llvm::Type::getDoubleTy(context_) : llvm::Type::getFloatTy(context_);
                break;
            }
            case sema::Type::Kind::Str:
            case sema::Type::Kind::Slice:
                result = llvm::StructType::get(context_, {llvm::PointerType::getUnqual(context_), llvm::Type::getInt64Ty(context_)});
                break;
            case sema::Type::Kind::Pointer:
                result = llvm::PointerType::getUnqual(context_);
                break;
            case sema::Type::Kind::Interface: // where its value is, and the table of its functions
            case sema::Type::Kind::Function: // the code, and what it took from around it (null if nothing)
                result = llvm::StructType::get(context_, {llvm::PointerType::getUnqual(context_), llvm::PointerType::getUnqual(context_)});
                break;
            case sema::Type::Kind::Array: {
                const auto &array = static_cast<const sema::ArrayType &>(type);
                result = llvm::ArrayType::get(lower(*array.element), array.length);
                break;
            }
            case sema::Type::Kind::Tuple: {
                std::vector<llvm::Type *> elements;
                for (const sema::Type *element : static_cast<const sema::TupleType &>(type).elements)
                    elements.push_back(lower(*element));
                result = llvm::StructType::get(context_, elements);
                break;
            }
            case sema::Type::Kind::Struct:
                return lower_struct(static_cast<const sema::StructType &>(type));
            case sema::Type::Kind::Union:
                result = lower_union(static_cast<const sema::UnionType &>(type));
                break;
            case sema::Type::Kind::Null:
                result = llvm::StructType::get(context_);
                break;
        }
        lowered_[&type] = result;
        return result;
    }

    // Named, and given its fields after it's remembered: a struct can point to its own type.
    llvm::Type *TypeLowering::lower_struct(const sema::StructType &type) {
        auto *structure = llvm::StructType::create(context_, sema::to_string(type)); // Pair<i32, f64>
        lowered_[&type] = structure;

        std::vector<llvm::Type *> fields;
        for (const auto &field : type.fields) fields.push_back(lower(*field.type));
        structure->setBody(fields);
        return structure;
    }

    llvm::Type *TypeLowering::lower_union(const sema::UnionType &type) {
        std::uint64_t largest = 0;
        llvm::Align strictest(1);
        for (const sema::Type *part : type.parts) {
            if (part->kind == sema::Type::Kind::Void) continue; // fails IoError, from a function that gives nothing else
            llvm::Type *lowered = lower(*part);
            largest = std::max<std::uint64_t>(largest, layout_.getTypeAllocSize(lowered));
            strictest = std::max(strictest, layout_.getABITypeAlign(lowered));
        }
        const std::uint64_t unit = strictest.value();
        llvm::Type *room = llvm::ArrayType::get(llvm::Type::getIntNTy(context_, static_cast<unsigned>(unit * 8)), (largest + unit - 1) / unit);
        return llvm::StructType::get(context_, {llvm::Type::getInt32Ty(context_), room});
    }

    llvm::FunctionType *TypeLowering::lower_function(const sema::FunctionType &type) {
        std::vector<llvm::Type *> params;
        for (const sema::Type *param : type.params) params.push_back(lower(*param));
        return llvm::FunctionType::get(lower(*type.result), params, type.is_c_variadic);
    }

    llvm::FunctionType *TypeLowering::lower_c_function(const sema::FunctionType &type) {
        auto *pointer = llvm::PointerType::getUnqual(context_);
        std::vector<llvm::Type *> params;
        for (const sema::Type *param : type.params)
            params.push_back(param->kind == sema::Type::Kind::Function ? pointer : lower(*param));
        return llvm::FunctionType::get(lower(*type.result), params, type.is_c_variadic);
    }

    llvm::FunctionType *TypeLowering::lower_value_call(const sema::FunctionType &type) {
        std::vector<llvm::Type *> params{llvm::PointerType::getUnqual(context_)};
        for (const sema::Type *param : type.params) params.push_back(lower(*param));
        return llvm::FunctionType::get(lower(*type.result), params, false);
    }
} // namespace eliz::codegen

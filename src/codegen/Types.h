#pragma once

#include "sema/Type.h"
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Type.h>
#include <unordered_map>

namespace eliz::codegen {
    // The LLVM type for each checker type:
    //   i24 -> i24, bool -> i1, rune -> i32, f64 -> double
    //   str and []T -> { ptr, i64 }: where the bytes or elements start, and how many there are
    //   *T -> ptr, [4]T -> [4 x T], (A, B) -> { A, B }, structs -> named structs
    //   a function value -> { ptr, ptr }: code that takes what's shared as its first parameter, and
    //   what's shared, which is null unless it's a lambda that took something from around it
    //   A | B -> { i32, [k x iN] }: which part it holds, then room for the largest part, in units
    //   of the strictest alignment among them; null -> {}
    class TypeLowering {
    public:
        TypeLowering(llvm::LLVMContext &context, const llvm::DataLayout &layout) : context_(context), layout_(layout) {}

        llvm::Type *lower(const sema::Type &type);
        // the type of a function itself, for declaring and calling it
        llvm::FunctionType *lower_function(const sema::FunctionType &type);
        // a C function's: a callback it takes is a plain pointer to a function
        llvm::FunctionType *lower_c_function(const sema::FunctionType &type);
        // what a function value's code is called with: what's shared, then the arguments
        llvm::FunctionType *lower_value_call(const sema::FunctionType &type);

    private:
        llvm::Type *lower_struct(const sema::StructType &type);
        llvm::Type *lower_union(const sema::UnionType &type);

        llvm::LLVMContext &context_;
        const llvm::DataLayout &layout_;
        std::unordered_map<const sema::Type *, llvm::Type *> lowered_;
    };
} // namespace eliz::codegen

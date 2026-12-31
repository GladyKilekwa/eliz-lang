#pragma once

#include "sema/Type.h"
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Type.h>
#include <unordered_map>

namespace eliz::codegen {
    // The LLVM type for each checker type:
    //   i24 -> i24, bool -> i1, rune -> i32, f64 -> double
    //   str and []T -> { ptr, i64 }: where the bytes or elements start, and how many there are
    //   *T -> ptr, [4]T -> [4 x T], (A, B) -> { A, B }, structs -> named structs
    //   a function value -> ptr, since it's the function's address
    class TypeLowering {
    public:
        explicit TypeLowering(llvm::LLVMContext &context) : context_(context) {}

        llvm::Type *lower(const sema::Type &type);
        // the type of a function itself, for declaring and calling it
        llvm::FunctionType *lower_function(const sema::FunctionType &type);

    private:
        llvm::Type *lower_struct(const sema::StructType &type);

        llvm::LLVMContext &context_;
        std::unordered_map<const sema::Type *, llvm::Type *> lowered_;
    };
} // namespace eliz::codegen

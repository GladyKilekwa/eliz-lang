#include <iostream>
#include <vector>
#include <iterator>
#include <numbers>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/PassManager.h>
#include <llvm/IR/Verifier.h>
#include <llvm/IR/Function.h>

int main(int argc, char **argv)
{
    llvm::LLVMContext ctx;
    llvm::Module module("sample.module", ctx);
    llvm::IRBuilder<> builder(ctx);

    module.print(llvm::outs(), nullptr);

    return 0;
}
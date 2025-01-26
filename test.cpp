#include <iostream>
#include <vector>
#include <cstdlib>
#include <iterator>
#include <string>
#include <algorithm>
#include <set>
#include "include/basic.hpp"

int main() {
    const int* ptr = new int(10);
    std::cout << "Pointer: " << std::hex << ptr << std::endl;
    delete ptr;
    return 0;
}

// #include <llvm/IR/Type.h>
// #include <llvm/IR/Module.h>
// #include <llvm/IR/LLVMContext.h>
// #include <llvm/IR/IRBuilder.h>
// // #include <llvm/IR/BasicBlock.h>
// #include <llvm/IR/Instructions.h>
// #include <llvm/IR/DerivedTypes.h>
// #include <llvm/IR/Constants.h>
// // #include <llvm/IR/GlobalVariable.h>
// #include <llvm/IR/PassManager.h>
// #include <llvm/IR/Verifier.h>
// #include <llvm/IR/Function.h>

// #define int32 builder.getInt32Ty()
// #define byte  builder.getInt8Ty()

// int main()
// {
//     llvm::LLVMContext ctx;
//     llvm::Module module("sample.module", ctx);
//     llvm::IRBuilder<> builder(ctx);



//     auto ty = llvm::StructType::create(ctx, {int32, byte, byte}, "Foo", true);
//     ty->setBody(nullptr);
    
//     ty->print(llvm::errs());
//     llvm::errs() << "\n\n ---------------- \n";








//     // llvm::StructType *st = llvm::StructType::create(ctx, "eliz.lambda.capture.1");

//     // llvm::Function *fn = llvm::Function::Create(
//     //     llvm::FunctionType::get(builder.getInt32Ty(), { st }, false),
//     //     llvm::Function::ExternalLinkage,
//     //     "eliz.lambda.1",
//     //     module
//     // );

//     // st->setBody({
//     //     fn->getType(),
//     //     builder.getInt32Ty(),
//     //     builder.getInt8PtrTy()
//     // });

//     // fn->arg_begin()->setName("__lambda_capture");

//     // fn->addFnAttr("eliz.lambda");

//     // auto fn_entry = llvm::BasicBlock::Create(ctx, "entry", fn);
//     // builder.SetInsertPoint(fn_entry);
//     // builder.CreateRet(builder.getInt32(0));

//     // // std::cout << "Is a lambda ??: " << std::boolalpha << fn->hasFnAttribute("eliz.lambda") << "\n";

//     module.print(llvm::outs());

//     return 0;
// }
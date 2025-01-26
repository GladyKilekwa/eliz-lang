#pragma once
#include "../AST.h"
#include "../IR/Module.h"

namespace eliz {
    namespace codegen {
        struct Context {
            llvm::Function* function = nullptr;

        };
        class LLVMGenerator {
        protected:
            llvm::LLVMContext* ctx = nullptr;
            llvm::Module* module = nullptr;
            llvm::IRBuilder<>* builder = nullptr;
            Context codegenCtx;

            llvm::Target* target = nullptr;
            llvm::TargetMachine* targetMachine = nullptr;
            std::string targetTriple;

            llvm::Function* initGlobalsFn = nullptr;

            llvm::Function* createLLVMFnProto(
                std::string fnName,
                llvm::FunctionType* fnType
            ) {
                llvm::Function* fn = llvm::Function::Create(
                    fnType,
                    llvm::Function::ExternalLinkage,
                    fnName,
                    *module
                );

                llvm::verifyFunction(*fn);
                return fn;
            }

            inline llvm::BasicBlock* createLLVMBB(std::string name, llvm::Function* fn = nullptr) {
                return llvm::BasicBlock::Create(*ctx, name, fn);
            }

            void createLLVMFnEntryBlock(llvm::Function* fn) {
                llvm::BasicBlock* entry = createLLVMBB("entry", fn);
                builder->SetInsertPoint(entry);
                if (fn->getName() == "main") {
                    // Call to `eliz.init.globals`
                    // builder->CreateCall(initGlobalsFn);
                }
            }

            llvm::AllocaInst* createLLVMEntryBlockAlloca(llvm::Function* fn, const std::string varName, llvm::Type* ty) {
                llvm::IRBuilder<> tmpB(&fn->getEntryBlock(), fn->getEntryBlock().begin());
                return tmpB.CreateAlloca(ty, nullptr, varName);
            }

        public:
            LLVMGenerator(std::string module_name) {
                ctx = new llvm::LLVMContext();
                module = new llvm::Module(module_name, *ctx);
                builder = new llvm::IRBuilder<>(*ctx);

#ifdef __ELIZ_WINDOWS__
                // Disable opaque pointers (not supported in Eliz yet)
                ctx->setOpaquePointers(false);
#endif // __ELIZ_WINDOWS__

                // Target machine configuration
                llvm::InitializeAllTargetInfos();
                llvm::InitializeAllTargets();
                llvm::InitializeAllTargetMCs();
                llvm::InitializeAllAsmParsers();
                llvm::InitializeAllAsmPrinters();

                // cpu-vendor-kernel-os
                targetTriple = llvm::sys::getDefaultTargetTriple();

                module->setTargetTriple(targetTriple);
                std::string error;
                auto target = llvm::TargetRegistry::lookupTarget(targetTriple, error);

                // Print an error and exit if we couldn't find the requested target.
                // This generally occurs if we've forgotten to initialise the
                // TargetRegistry or we have a bogus target triple.
                if (!target) {
                    std::cerr << "(codegen) Failed to find target: " << error << std::endl;
                    exit(EXIT_FAILURE);
                }

                auto CPU = "generic";
                auto features = "";

                llvm::TargetOptions opt;
                auto RM = llvm::Reloc::DynamicNoPIC;
                targetMachine =
                    target->createTargetMachine(targetTriple, CPU, features, opt, RM);

                module->setDataLayout(targetMachine->createDataLayout());
                module->addModuleFlag(llvm::Module::ModFlagBehavior::Error,
                                    "wchar_size", 2);
                module->setPICLevel(llvm::PICLevel::Level::BigPIC);

#ifdef __ELIZ_WINDOWS__
                module->setUwtable(llvm::UWTableKind::Async);
#endif
            }


            void compile(ir::IRModule* irmod) {
                for (auto inst: irmod->getInstList()) {
                    DEBUG << inst->toString() << "\n";
                    compile(inst);
                }
            }

            llvm::Value* compile(ir::IRInst* inst) {
                switch (inst->getInstID()) {
                    case ir::IRInstID::Function:
                        return compile(static_cast<ir::IRFunction*>(inst));

                    case ir::IRInstID::Variable:
                        return compile(static_cast<ir::IRVariable*>(inst));

                    case ir::IRInstID::Return:
                        return compile(static_cast<ir::IRReturn*>(inst));

                    case ir::IRInstID::Value:
                        return compile(static_cast<ir::IRValue*>(inst));

                    default:
                        DEBUG << "ERR: Undefined instruction ID\n";
                        return nullptr;
                }

                return nullptr;
            }

            llvm::Function* compile(ir::IRFunction* func) {
                DEBUG << "[1] Function LLVM\n";
                std::string function_name = func->getFunctionSymbol();
                std::vector<llvm::Type*> function_params_ty;

                for (auto t: func->getFunctionTy()->getParamTy()) {
                    if (t != nullptr) {
                        function_params_ty.push_back(compile(t));
                        DEBUG << t->toString() << ": Function param #" << function_params_ty.size() << "\n";
                    }
                }
                DEBUG << "[2] Function LLVM\n";

                DEBUG << func->getFunctionTy()->getReturnTy()->toString() << ": Function return type\n";

                llvm::Function* fn = nullptr;
                fn = module->getFunction(function_name);

                if (!fn) {
                    // Function does not exist in the module
                    fn = createLLVMFnProto(
                        function_name,
                        llvm::FunctionType::get(compile(func->getFunctionTy()->getReturnTy()), function_params_ty, false)
                    );
                } else if (!func->getInstList().empty() && !fn->isDeclaration()) {
                    Exception(
                        ExceptionType::CompilationException, 
                        ExceptionKind::Error,
                        "Function `" + function_name + "` already defined in this module"
                    ).log();

                    exit(EXIT_FAILURE);
                } else if (func->getInstList().empty()) {
                    Exception(
                        ExceptionType::CompilationException, 
                        ExceptionKind::Error,
                        "Function `" + function_name + "` already declared in this module"
                    ).log();

                    exit(EXIT_FAILURE);
                }


                // Check if the function body is empty.
                // If empty, return the function declaration
                if (func->getInstList().empty()) {
                    return fn;
                }

                codegenCtx.function = fn;

                DEBUG << "[3] Function LLVM\n";

                createLLVMFnEntryBlock(fn);

                if (func->getFunctionSymbol() == "main") {
                    fn->setDSOLocal(true);
                    fn->addFnAttr(llvm::Attribute::MustProgress);
                    fn->addFnAttr(llvm::Attribute::NoInline);
                    fn->addFnAttr(llvm::Attribute::OptimizeNone);
                }

                
                unsigned int idx = 0;
                llvm::Function::arg_iterator AI, AE;


                for (AI = fn->arg_begin(), AE = fn->arg_end(); AI != AE; ++AI, ++idx) {
                    DEBUG << "[4] Function LLVM\n";

                    AI->setName(func->getParamList()[idx]);
                    DEBUG << "[4.25] Function LLVM\n";

                    llvm::Value* alloca = createLLVMEntryBlockAlloca(fn, func->getParamList()[idx], function_params_ty[idx]);
                    // ELLVM->builder->CreateStore(AI, alloca);
                    // if (proto->parameters[Idx].third)
                    // {
                    //     AI->addAttr(llvm::Attribute::AttrKind::ByRef);
                    // }

                    // Variable *argAsVar = new Variable(alloca, std::string(AI->getName()));
                    // argAsVar->setPos(proto->parameters[Idx].first->position);
                    // fnScopes[func]->addVar(argAsVar);
                    DEBUG << "[4.5] Function LLVM\n";
                }

                for (auto ir: func->getInstList()) {
                    DEBUG << "Compiling function inst to LLVM IR...\n";
                    compile(ir);
                    DEBUG << "Instruction compiled!\n";
                }

                DEBUG << "[5] Function LLVM\n";


                return fn;
            }

            llvm::Value* compile(ir::IRVariable* var) {

                auto value = compile(var->getValue());
                llvm::Value* alloca = createLLVMEntryBlockAlloca(codegenCtx.function, var->getVariableName(), var->getVariableTy() ? compile(var->getVariableTy()) : value->getType());

                if (value) {
                    builder->CreateStore(
                        value,
                        alloca
                    );
                }

                DEBUG << var->getVariableTy() << ": Var type\n";

                return alloca;
            }

            llvm::Value* compile(ir::IRReturn* irret) {
                if (!irret->hasValue()) {
                    return builder->CreateRet(llvm::Constant::getNullValue(codegenCtx.function->getReturnType()));
                }

                llvm::Value* val = compile(irret->getValue());

                return builder->CreateRet(val);
            }

            llvm::Value* compile(ir::IRValue* irvalue) {
                if (!irvalue) {
                    return nullptr;
                }

                switch (irvalue->getValueID()) {
                    case ir::IRValueID::Number: {
                        auto num = static_cast<ir::IRNumber*>(irvalue);
                        if (num->isFP()) {
                            return llvm::ConstantFP::get(llvm::Type::getDoubleTy(*ctx), num->getValue());
                        } else {
                            return llvm::ConstantInt::get(llvm::Type::getInt32Ty(*ctx), num->getValue());
                        }
                    } break;

                    case ir::IRValueID::String: {
                        auto str = static_cast<ir::IRString*>(irvalue);
                        return builder->CreateGlobalStringPtr(str->getValue(), "const.str");
                    } break;

                    default:
                        break;
                }

                return llvm::ConstantInt::get(llvm::Type::getInt32Ty(*ctx), 0);
            }

            llvm::Type* compile(ir::IRType* ty) {
                switch (ty->getTypeID()) {
                case ir::IRTypeID::Function: {
                    return llvm::FunctionType::get(llvm::Type::getVoidTy(*ctx), {}, false);
                } break;

                case ir::IRTypeID::Primitive: {
                    const auto t1 = static_cast<ir::IRPrimitiveType*>(ty); 

                    DEBUG << "Is primitive!\n";

                    if (t1->getPrimitiveID() == ir::IRPrimitiveTypeID::Integer) {
                    DEBUG << "Is integer!\n";
                        const auto t2 = static_cast<ir::IRIntegerType*>(t1);
                        return llvm::Type::getIntNTy(*ctx, t2->getSize());
                    }
                } break;

                case ir::IRTypeID::Pointer: {
                    auto t = static_cast<ir::IRPointerType*>(ty);
                    auto elementTy = compile(t->getElementType());

                    if (elementTy)
                        return elementTy->getPointerTo();
                } break;
                
                default:
                    break;
                }

                return llvm::Type::getVoidTy(*ctx);
            }

            void write(fs::path outputFile = "out.ll") {
                std::error_code errorCode;
                llvm::raw_fd_ostream outLL(outputFile.string(), errorCode);
                outLL << "; This program has been generated by the Eliz compiler (powered by LLVM)\n"
                      << "; Generated on " << bsc::getCurrentDateAsStr() << " at " << bsc::getCurrentTimeAsStr() << "\n";
                module->print(outLL, nullptr);
            }
        };
    }
}

// Import the differents LLVM codegen
// #include "codegen/alias_stmt_codegen.h"
// #include "codegen/assign_expr_codegen.h"
// #include "codegen/binary_expr_codegen.h"
// #include "codegen/block_stmt_codegen.h"
// #include "codegen/bool_expr_codegen.h"
// #include "codegen/call_expr_codegen.h"
// #include "codegen/char_expr_codegen.h"
// #include "codegen/func_stmt_codegen.h"
// #include "codegen/identifier_expr_codegen.h"
// #include "codegen/if_expr_codegen.h"
// #include "codegen/if_stmt_codegen.h"
// #include "codegen/import_stmt_codegen.h"
// #include "codegen/jump_stmt_codegen.h"
// #include "codegen/member_expr_codegen.h"
// #include "codegen/null_expr_codegen.h"
// #include "codegen/numeric_expr_codegen.h"
// #include "codegen/program_codegen.h"
// #include "codegen/return_stmt_codegen.h"
// #include "codegen/sizeof_expr_codegen.h"
// #include "codegen/string_expr_codegen.h"
// #include "codegen/struct_decl_codegen.h"
// #include "codegen/struct_literal_expr_codegen.h"
// #include "codegen/subscript_expr_codegen.h"
// #include "codegen/unary_expr_codegen.h"
// #include "codegen/var_decl_codegen.h"
// #include "codegen/while_stmt_codegen.h"
// #include "codegen/defer_stmt_codegen.h"
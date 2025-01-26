#pragma once

#include "../AST.h"
#include "../Eliz.h"

#include "Module.h"
#include "Type.h"
#include "Value.h"
#include "Function.h"
#include "Variable.h"

#include <string>

namespace eliz {
    namespace ir {

        class IRGenerator {
        public:
            IRGenerator() {}

            IRModule* compileToIR(
                const ast::Program* prog,
                const std::string module_name = "<module>"
            ) {
                DEBUG << "[IR/Generator.h] compileToIR(): begin\n";
                IRModule* mod = new IRModule(module_name);

                if (!prog) {
                    DEBUG << "[IR/Generator.h] compileToIR(): null AST\n";
                    return mod;
                }

                for (auto st: prog->body) {
                    mod->addInst(genInst(st, mod));
                }
                
                DEBUG << "[IR/Generator.h] compileToIR(): end\n";

                return mod;
            }

            IRInst* genInst(ast::Stmt* stmt, IRModule* module) {
                if (!stmt) {
                    return nullptr;
                }

                IRInst* inst = nullptr;
                
                switch (stmt->tag) {
                case ast::Stmt::FUNC_DECL_STMT:
                    inst = genFnDecl(static_cast<ast::FuncDeclStmt*>(stmt), module);
                    break;

                case ast::Stmt::FUNC_DEF_STMT:
                    inst = genFnDef(static_cast<ast::FuncDefStmt*>(stmt), module);
                    break;

                case ast::Stmt::VAR_DECL_STMT:
                    inst = genVarDecl(static_cast<ast::VarDeclStmt*>(stmt), module);
                    break;

                case ast::Stmt::RETURN_STMT:
                    inst = genRetInst(static_cast<ast::ReturnStmt*>(stmt), module);
                    break;
                
                default:
                    inst = genValue(stmt, module);
                    break;
                }

                return inst;
            }

            IRValue* genValue(ast::Stmt* stmt, IRModule* module) {
                if (!stmt) {
                    return nullptr;
                }

                IRValue* val = nullptr;
                
                switch (stmt->tag) {
                case ast::Stmt::NUMERIC_LITERAL_EXPR:
                    val = genNumValue(static_cast<ast::NumericLiteralExpr*>(stmt), module);
                    break;

                case ast::Stmt::STRING_LITERAL_EXPR:
                    val = genStringValue(static_cast<ast::StringLiteralExpr*>(stmt), module);
                    break;

                default:
                    break;
                }

                return val;
            }

        private:
            IRType* genType(ast::Type* ty) {
                if (!ty) {
                    // ...invalid type
                    return nullptr;
                }

                if (ty->tag == ast::Type::TypeTag::Base) {
                    ast::BaseType* casted_ty = static_cast<ast::BaseType*>(ty);

                    if ((casted_ty->id.at(0) == 'i' || casted_ty->id.at(0) == 'u') && isdigit(casted_ty->id.at(1))) {
                        auto const integer = new IRIntegerType();
                        auto const intsize = atoi(casted_ty->id.substr(1, casted_ty->id.size() - 1).c_str());
                        
                        integer->setSize(intsize);
                        integer->setSigned(casted_ty->id.at(0) == 'i');
                        return integer;
                    }

                    return new IRPrimitiveType();
                } else if (ty->tag == ast::Type::TypeTag::Pointer) {
                    auto element_ty = genType(static_cast<ast::PointerType*>(ty)->base);
                    IRPointerType* ptr = new IRPointerType();
                    ptr->setElementType(element_ty);

                    return ptr;
                }

                return nullptr;
            }
            IRInst* genFnDecl(ast::FuncDeclStmt* fn, IRModule* module) {
                IRFunction* func = new IRFunction(fn->name->symbol);
                std::vector<IRType*> func_params_ty;
                std::vector<std::string> func_params_name;
                for (auto p: fn->parameters) {
                    func_params_ty.push_back(genType(p.second));
                    func_params_name.push_back(p.first->symbol);
                }
                IRFunctionType* ty = new IRFunctionType(genType(fn->return_type), func_params_ty);

                func->setFunctionTy(ty);
                func->setParamList(func_params_name);
                return func;
            }
            IRInst* genFnDef(ast::FuncDefStmt* fn, IRModule* module) {
                IRFunction* proto = static_cast<IRFunction*>(genFnDecl(fn->proto, module));
                for (auto s: fn->body) {
                    if (s != nullptr)
                        proto->addInst(genInst(s, module));
                }
                return proto;
            }
            IRInst* genVarDecl(ast::VarDeclStmt* var, IRModule* module) {
                auto variable = new IRVariable(var->identifier, genType(var->type), var->is_constant, genValue(var->value, module));
                return variable;
            }
            IRInst* genRetInst(ast::ReturnStmt* ret, IRModule* module) {
                return new IRReturn(genValue(ret->value, module));
            }
            IRValue* genNumValue(ast::NumericLiteralExpr* num, IRModule* module) {
                return new IRNumber(num->value, num->is_fp);
            }
            IRValue* genStringValue(ast::StringLiteralExpr* str, IRModule* module) {
                return new IRString(str->value);
            }
        };

    } // namespace ir
} // namespace eliz

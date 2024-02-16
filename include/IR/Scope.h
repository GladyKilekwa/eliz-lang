#pragma once

#include <vector>
#include <map>
#include <string>

#include "Variable.h"
#include "../AST.h"

namespace eliz
{
    namespace IR
    {

        class Scope
        {
        protected:
            Scope *mParent = nullptr;
            std::vector<Scope *> mChildren;
            std::map<std::string, Variable *> mVars;
            std::vector<ast::Stmt *> mDefers;

        public:
            Scope(Scope *ParentScope = nullptr) : mParent(ParentScope) {}

            void addVar(Variable *Var)
            {
                if (Var != nullptr)
                    this->mVars[Var->getName()] = Var;
            }

            void addVar(std::string VarName, Variable *Var)
            {
                if (Var != nullptr)
                    this->mVars[VarName] = Var;
            }

            void freeVars()
            {
                // Defer statements
                for (auto s : mDefers)
                {
                    if (s == nullptr)
                        continue;

                    // s->codegen(ast::CodegenContext());
                }

                for (auto it = this->mVars.begin(); it != this->mVars.end(); it++)
                {
                    // if (it->second->getType()->isStructTy() && (structsMethods.find(it->second->getType()) != structsMethods.end()))
                    // {
                    //     auto stm = structsMethods.at(it->second->getType());
                    //     if (stm.find(OVERLOADED_OP["DESTROY"]) != stm.end())
                    //     {
                    //         auto fn = stm.at(OVERLOADED_OP["DESTROY"]);
                    //         ELLVM->builder->CreateCall(fn, {fn->getArg(0)->hasAttribute(llvm::Attribute::ByRef) ? it->second->getPointer() : it->second->getValue()});
                    //     }
                    // }

                    if (it->second->getUses() == 0 && it->first.front() != '_')
                        ELLVM->warnLog("'" + it->first + "' has never been used in this scope", it->second->getPos(), "Prefix it with an underscore if it is on purpose: '_" + it->first + "'");
                }

                this->mVars.clear();
            }

            Variable *findLocalVar(std::string VarName)
            {
                return this->mVars.find(VarName) == this->mVars.end() ? nullptr : this->mVars.at(VarName);
            }

            bool hasLocalVariable(std::string VarName)
            {
                return this->mVars.find(VarName) != this->mVars.end();
            }

            bool hasVar(std::string VarName)
            {
                return findVar(VarName) != nullptr;
            }

            Variable *findVar(std::string VarName)
            {
                if (hasLocalVariable(VarName))
                    return findLocalVar(VarName);

                if (hasParent())
                    return this->mParent->findVar(VarName);

                return nullptr;
            }

            auto getVars() -> std::map<std::string, eliz::Variable *>
            {
                return this->mVars;
            }

            void setParent(Scope *Parent)
            {
                this->mParent = Parent;
            }

            Scope *getParent()
            {
                return this->mParent;
            }

            bool hasParent()
            {
                return this->mParent != nullptr;
            }

            void addChildScope(Scope *Child)
            {
                this->mChildren.push_back(Child);
            }

            Scope *getLastChildScope()
            {
                return this->mChildren.back();
            }

            void addDefer(ast::Stmt *s)
            {
                mDefers.push_back(s);
            }
        };

    } // namespace IR
} // namespace eliz

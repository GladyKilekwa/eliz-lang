#pragma once

#include "Value.h"
#include <string>

namespace eliz
{
    namespace IR
    {

        class Variable : public Value
        {
        protected:
            Value *pointer;
            std::string name;
            Loc pos;

            bool is_global = false;

            uint64_t uses = 0;

        public:
            Variable(Value *Pointer, std::string Name, bool IsGlobal = false, Value *DefaultValue = nullptr, bool IsConst = false, Loc Pos = Loc())
                : pointer(Pointer), name(Name), is_global(IsGlobal), pos(Pos)
            {
                DEBUG << "START: eliz::IR::Variable CTOR\n";
                m_is_const = IsConst;
                // if (DefaultValue != nullptr && Pointer != nullptr)
                // {
                //     if (is_global)
                //     {
                //         static_cast<llvm::GlobalVariable *>(Pointer)->setInitializer(
                //             static_cast<llvm::Constant *>(DefaultValue) != nullptr ? static_cast<llvm::Constant *>(DefaultValue) : llvm::Constant::getNullValue(pointer->getType()->getNonOpaquePointerElementType()));
                //     }
                //     else
                //         ELLVM->builder->CreateStore(DefaultValue, pointer);
                // }
                DEBUG << "END: eliz::IR::Variable CTOR\n";
            }

            Variable() = default;
            ~Variable() = default;

            bool isConst()
            {
                return this->is_const;
            }

            std::string getName()
            {
                return this->name;
            }

            Value *getValue()
            {
                this->uses++;
                return nullptr /*ELLVM->builder->CreateLoad(this->pointer->getType()->getNonOpaquePointerElementType(), this->pointer, "var.load")*/;
            }

            Value *getPointer()
            {
                this->uses++;
                return this->pointer;
            }

            Type *getType()
            {
                return nullptr /*this->pointer->getType()->getNonOpaquePointerElementType()*/;
            }

            uint64_t getUses()
            {
                return this->uses;
            }

            void setName(std::string newName)
            {
                this->name = newName;
            }

            void setValue(Value *newValue)
            {
                if (is_const)
                {
                    Builder::errLog("Cannot change the value of an immutable variable", this->getPos());
                    return;
                }

                // if (newValue != nullptr)
                // {
                //     if (newValue->getType() != this->getType())
                //     {
                //         newValue = castTo(newValue, this->getType(), this->getPos());
                //     }
                //     ELLVM->builder->CreateStore(newValue, this->pointer);
                // }
            }

            void setPointer(Value *newPointer)
            {
                this->pointer = newPointer;
            }

            Loc getPos()
            {
                return this->pos;
            }

            void setPos(Loc position)
            {
                this->pos = position;
            }
        };

    } // namespace IR
} // namespace eliz

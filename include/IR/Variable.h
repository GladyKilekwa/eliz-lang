#pragma once

#include "Instruction.h"
#include "Type.h"

#include <string>

namespace eliz {
    namespace ir {

        class IRVariable: public IRInst {
        protected:
            std::string _name;
            IRValue* _value = nullptr;
            bool _const = false;

        public:
            IRVariable(
                std::string name,
                IRType* ty,
                bool isConst = false,
                IRValue* value = nullptr
            ): _name(name),
               _const(isConst),
               _value(value)
            {
                _inst_id = IRInstID::Variable;
                _ty = ty;

                // Variable type inference
                if (ty == nullptr && value != nullptr) {
                    _ty = value->getTy();
                }
            }
            ~IRVariable() {}

            inline const bool isConst() {
                return _const;
            }

            inline const auto& getValue() {
                return _value;
            }

            inline const auto& hasValue() {
                return _value != nullptr;
            }

            IRVariable& setValue(IRValue* value) {
                _value = value;
                return *this;
            }

            IRVariable& deleteValue() {
                _value = nullptr;
                return *this;
            }

            const std::string getVariableName() {
                return _name;
            }

            IRType*& getVariableTy() {
                return _ty;
            }

            IRVariable& setVariableTy(IRType* ty) {
                _ty = ty;
                return *this;
            }

            const std::string toString() {
                return "<var> " + _name + " " + (_ty ? _ty->toString() : "") + (_value ? " = " + _value->toString() : "");
            }
        };
        
    } // namespace ir
} // namespace eliz

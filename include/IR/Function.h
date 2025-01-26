#pragma once

#include "Instruction.h"
#include "Type.h"

#include <string>

namespace eliz {
    namespace ir {

        class IRFunction: public IRInst {
        protected:
            std::string _symbol;
            IRFunctionType* _ty = nullptr;
            std::vector<std::string> _params;
            std::vector<IRInst*> _body;

        public:
            IRFunction(
                std::string symbol
            ): _symbol(symbol) {
                _inst_id = IRInstID::Function;
            }
            ~IRFunction() {}

            inline const auto& getParamList() {
                return _params;
            }

            IRFunction& setParamList(std::vector<std::string> params) {
                _params = params;
                return *this;
            }

            inline const auto& getInstList() {
                return _body;
            }

            IRFunction& addInst(IRInst* inst) {
                _body.push_back(inst);
                return *this;
            }

            IRFunction& removeInst(size_t index) {
                _body.erase(_body.begin() + index);
                return *this;
            }

            IRFunction& removeLastInst() {
                _body.pop_back();
                return *this;
            }

            const std::string getFunctionSymbol() {
                return _symbol;
            }

            IRFunctionType*& getFunctionTy() {
                return _ty;
            }

            IRFunction& setFunctionTy(IRFunctionType* ty) {
                _ty = ty;
                return *this;
            }

            const std::string toString() {
                std::stringstream ss;
                ss << "<func> " + _symbol + " " + _ty->toString();

                if (!_body.empty()) {
                    ss << ":\n";
                    for (auto inst: _body) {
                        if (inst)
                            ss << "  " << inst->toString() << "\n";
                    }
                }

                return ss.str();
            }
        };

        class IRReturn: public IRInst {
        protected:
            IRValue* _value = nullptr;

        public:
            IRReturn(
                IRValue* value = nullptr
            ): _value(value)
            {
                _inst_id = IRInstID::Return;

                // Variable type inference
                if (value != nullptr) {
                    _ty = value->getTy();
                }
            }
            ~IRReturn() {}

            inline const auto& getValue() {
                return _value;
            }

            inline const auto& hasValue() {
                return _value != nullptr;
            }

            IRReturn& setValue(IRValue* value) {
                _value = value;
                return *this;
            }

            IRReturn& deleteValue() {
                _value = nullptr;
                return *this;
            }

            const std::string toString() {
                return "<ret> " + _value->toString();
            }
        };
        
    } // namespace ir
} // namespace eliz

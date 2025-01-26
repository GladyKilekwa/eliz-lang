#pragma once

#include <string>
#include <vector>
#include <iostream>
#include <ostream>

#include "../Eliz.h"
#include "../Exception.h"
#include "Instruction.h"
#include "Value.h"
#include "Function.h"
#include "Variable.h"

namespace eliz {
    namespace ir {

        // The `IRModule` class
        // After the parsing process, the AST will first be converted to
        // an intermediate form (thus the Eliz IR) before being compiled to `LLVM IR`.
        //
        // This class contains the all the IR coming from the AST.
        class IRModule {
        private:
            std::string _name;
            std::vector<IRInst*> _insts;

        public:
            IRModule(
                std::string name
            ): _name(name)
            {}

            const IRModule& addInst(IRInst* inst) {
                _insts.push_back(inst);
                return *this;
            }

            inline IRInst*& getInst(std::size_t index) {
                return _insts.at(index);
            }

            inline const std::vector<IRInst*>& getInstList() {
                return _insts;
            }

            const IRModule& print(std::ostream& outbuf) {

                for (IRInst* is: _insts) {
                    if (is != nullptr)
                        is->print(outbuf);
                }

                return *this;
            }
        };

    } // namespace ir
} // namespace eliz

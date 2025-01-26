#pragma once

#include <string>
#include <ostream>


#include "../Eliz.h"
#include "Type.h"

namespace eliz {
    namespace ir {
        
        enum class IRInstID {
            Undefined = 0,
            Value,
            Function,
            Variable,
            Return
        };

        class IRInst {
        protected:
            IRInstID _inst_id = IRInstID::Undefined;
            IRType* _ty = nullptr;

        public:
            IRInst() {}
            virtual ~IRInst() {}
            virtual const std::string toString() {
                return "<inst>";
            }
            
            IRInst& print(std::ostream& outbuf) {
                outbuf << toString() << '\n';
                return *this;
            }

            inline IRInstID getInstID() {
                return _inst_id;
            }

            // Return the instruction type (NOT ID!!)
            inline IRType*& getTy() {
                return _ty;
            }
        };

    } // namespace ir
} // namespace eliz

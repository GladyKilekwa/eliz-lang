#pragma once

#include "Type.h"
#include "Instruction.h"

namespace eliz {
    namespace ir {
        enum class IRValueID {
            Undefined = 0,
            Number,
            String,
            Call,
            VarRef
        };
        
        // enum class IRValueCategory {

        // };

        class IRValue: public IRInst {
        protected:
            IRValueID _value_id = IRValueID::Undefined;

        public:
            IRValue() { _inst_id = IRInstID::Value; }
            virtual ~IRValue() {}

            inline IRValueID getValueID() {
                return _value_id;
            }

            inline const std::string toString() {
                return "<value>";
            }
        };

        class IRNumber: public IRValue {
        protected:
            double _value = 0.0;
            bool _fp = false;

        public:
            IRNumber(
                double value = 0.0,
                bool fp = false
            ):
                _value(value),
                _fp(fp)
            {
                _inst_id = IRInstID::Value;
                _value_id = IRValueID::Number;
            }

            inline auto getValue() {
                return _value;
            }

            IRNumber& setValue(double val) {
                _value = val;
                return *this;
            }

            inline bool isFP() {
                return _fp;
            }
            
            inline const std::string toString() {
                std::stringstream ss;

                ss << (_fp ? "<fp> " : "<int> ") << (_fp ? _value : (int64_t) _value);

                return ss.str();
            }
        };

        class IRString: public IRValue {
        protected:
            std::string _value;

        public:
            IRString(
                std::string value = ""
            ):
                _value(value)
            {
                _inst_id = IRInstID::Value;
                _value_id = IRValueID::String;
            }

            inline auto getValue() {
                return _value;
            }

            IRString& setValue(std::string val) {
                _value = val;
                return *this;
            }
            
            inline const std::string toString() {
                return "<str> \"" + _value + "\"";
            }
        };
    }
}
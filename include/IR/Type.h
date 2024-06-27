#pragma once

namespace eliz {
    namespace ir {

        enum class IRTypeKind {
            Primitive, // i.e: i32, bool, double
            Function,  // i.e: fn(i32, i32) -> bool
            Generic,   // i.e: Box<T> 
        };
        
        class IRType {
        public:
            IRType() {}
        }
    }
}
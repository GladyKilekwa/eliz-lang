#pragma once

#include <stdint.h>
#include "Type.h"

namespace eliz {
namespace IR {

    enum class ValueKind {
        UNKNOWN
    };

    class Value {
    protected:
        Type*     m_type;
        ValueKind m_kind;
        bool      m_is_const;
        Loc       m_loc;

    public:
        Value(): m_kind(ValueKind::UNKNOWN) {}
        virtual ~Value() {}
        
        inline auto getKind() -> ValueKind {
            return m_kind;
        }

        inline auto isConst() -> bool {
            return m_is_const;
        }

        inline auto getType() -> Type* {
            return m_type;
        }

        inline auto getLoc() -> Loc {
            return m_loc;
        }
    };

} // namespace IR    
} // namespace eliz

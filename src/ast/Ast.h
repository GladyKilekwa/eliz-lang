#pragma once

#include "ast/Decl.h"
#include "ast/Expr.h"
#include "ast/Node.h"
#include "ast/Stmt.h"
#include "ast/Type.h"
#include "support/Diagnostic.h"
#include <string_view>
#include <vector>

namespace eliz::ast {
    struct Import {
        std::string_view path;  // "ESL/IO"
        std::string_view alias; // io in: import "ESL/IO" as io; empty when not renamed
        SourceLocation location;
    };

    // One parsed .elz file.
    struct File {
        std::string_view module_name;
        std::vector<Attribute> attributes; // the #(...) before module
        std::vector<Import> imports;
        std::vector<Ptr<Decl>> decls;
    };
} // namespace eliz::ast

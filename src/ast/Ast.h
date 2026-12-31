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
        std::string_view path;  // "esl/io"
        std::string_view alias; // out in: import "esl/io" as out; empty when not renamed
        SourceLocation location;
        SourceLocation path_location; // the path, with its quotes
        SourceLocation alias_location;
    };

    // One parsed .elz file.
    struct File {
        std::string_view module_name; // empty without a module line: then it can't be imported
        SourceLocation module_location;
        std::vector<Attribute> attributes; // the #(...) before module
        std::vector<Import> imports;
        std::vector<Ptr<Decl>> decls;
    };
} // namespace eliz::ast

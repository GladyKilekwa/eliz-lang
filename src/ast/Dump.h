#pragma once

#include "ast/Ast.h"
#include <string_view>

namespace eliz::ast {
    // Prints the tree for --dump-ast.
    void dump(const File &file, std::string_view file_name);
} // namespace eliz::ast

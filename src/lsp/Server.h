#pragma once

namespace eliz::lsp {
    // eliz lsp: answers an editor on stdin and stdout until it says to stop. The exit code is 0
    // when it asked to shut down first, as the protocol wants.
    int serve();
} // namespace eliz::lsp

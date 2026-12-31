#pragma once

#include <nlohmann/json.hpp>
#include <optional>

namespace eliz::lsp {
    using Json = nlohmann::json;

    // JSON-RPC messages over stdin and stdout, each after a Content-Length header, as editors
    // speak to language servers.
    class Transport {
    public:
        Transport();

        std::optional<Json> read();    // nullopt when the editor has gone
        bool has_more() const;         // another message is already waiting to be read
        void write(const Json &message);
    };
} // namespace eliz::lsp

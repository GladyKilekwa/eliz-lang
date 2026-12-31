#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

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

    private:
        bool fill(); // reads what stdin has into buffer_; false once it's closed

        std::string buffer_; // read from stdin, not yet taken as a message
    };
} // namespace eliz::lsp

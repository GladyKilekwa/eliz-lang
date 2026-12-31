#include "lsp/Transport.h"
#include "support/Platform.h"
#include <format>
#include <iostream>
#include <string>

#if ELIZ_OS_WINDOWS
    #include <fcntl.h>
    #include <io.h>
#endif

namespace eliz::lsp {
    Transport::Transport() {
#if ELIZ_OS_WINDOWS
        // otherwise Windows turns \n into \r\n, and the lengths stop matching
        _setmode(_fileno(stdin), _O_BINARY);
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        std::ios::sync_with_stdio(false); // so has_more can see what's already buffered
    }

    std::optional<Json> Transport::read() {
        std::size_t length = 0;
        std::string header;
        while (std::getline(std::cin, header)) {
            if (!header.empty() && header.back() == '\r') header.pop_back();
            if (header.empty()) break; // the blank line before the body
            constexpr std::string_view name = "Content-Length:";
            if (header.starts_with(name)) length = std::stoul(header.substr(name.size()));
        }
        if (!std::cin) return std::nullopt; // the editor closed the connection
        if (length == 0) {
            std::cerr << "eliz lsp: a message came without a Content-Length header\n";
            return std::nullopt;
        }

        std::string body(length, '\0');
        if (!std::cin.read(body.data(), static_cast<std::streamsize>(length))) {
            std::cerr << std::format("eliz lsp: a message ended after {} of its {} bytes\n", std::cin.gcount(), length);
            return std::nullopt;
        }
        return Json::parse(body, nullptr, false); // a discarded value if it isn't JSON
    }

    bool Transport::has_more() const { return std::cin.rdbuf()->in_avail() > 0; }

    void Transport::write(const Json &message) {
        const std::string body = message.dump(-1, ' ', false, Json::error_handler_t::replace);
        std::cout << "Content-Length: " << body.size() << "\r\n\r\n" << body;
        std::cout.flush();
    }
} // namespace eliz::lsp

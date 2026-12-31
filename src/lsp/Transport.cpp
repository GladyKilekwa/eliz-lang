#include "lsp/Transport.h"
#include "support/Platform.h"
#include <cstdio>
#include <format>
#include <iostream>
#include <string_view>

#if ELIZ_OS_WINDOWS
    #include <fcntl.h>
    #include <io.h>
#else
    #include <unistd.h>
#endif

namespace eliz::lsp {
    // stdin is read as raw bytes, not through std::cin: on Windows, std::cin saw a redirected
    // stdin as already ended
    Transport::Transport() {
#if ELIZ_OS_WINDOWS
        // otherwise Windows turns \n into \r\n, and the lengths stop matching
        _setmode(_fileno(stdin), _O_BINARY);
        _setmode(_fileno(stdout), _O_BINARY);
#endif
    }

    bool Transport::fill() {
        char chunk[65536];
#if ELIZ_OS_WINDOWS
        const int count = _read(0, chunk, sizeof chunk);
#else
        const auto count = ::read(0, chunk, sizeof chunk);
#endif
        if (count <= 0) return false;
        buffer_.append(chunk, static_cast<std::size_t>(count));
        return true;
    }

    // The headers end at the first empty line. A line is taken to end at \n, and any \r before
    // it is left out, so a stray \r (as some tools write on Windows) is no harm.
    std::optional<Json> Transport::read() {
        std::size_t length = 0;
        std::size_t body_start = 0;
        std::size_t start = 0;
        while (true) {
            const std::size_t end = buffer_.find('\n', start);
            if (end == std::string::npos) {
                if (!fill()) return std::nullopt; // the editor closed the connection
                continue;
            }
            std::string_view line(buffer_.data() + start, end - start);
            while (line.ends_with('\r')) line.remove_suffix(1);
            start = end + 1;
            if (line.empty()) {
                body_start = start;
                break;
            }
            constexpr std::string_view name = "Content-Length:";
            if (line.starts_with(name)) length = std::stoul(std::string(line.substr(name.size())));
        }
        if (length == 0) {
            std::cerr << "eliz lsp: a message came without a Content-Length header\n";
            return std::nullopt;
        }

        while (buffer_.size() < body_start + length) {
            if (!fill()) {
                std::cerr << std::format("eliz lsp: a message ended after {} of its {} bytes\n",
                                         buffer_.size() - body_start, length);
                return std::nullopt;
            }
        }
        const std::string body = buffer_.substr(body_start, length);
        buffer_.erase(0, body_start + length);
        return Json::parse(body, nullptr, false); // a discarded value if it isn't JSON
    }

    bool Transport::has_more() const { return !buffer_.empty(); }

    void Transport::write(const Json &message) {
        const std::string body = message.dump(-1, ' ', false, Json::error_handler_t::replace);
        const std::string framed = std::format("Content-Length: {}\r\n\r\n{}", body.size(), body);
        std::fwrite(framed.data(), 1, framed.size(), stdout);
        std::fflush(stdout);
    }
} // namespace eliz::lsp

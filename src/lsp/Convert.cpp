#include "lsp/Convert.h"
#include "support/Platform.h"
#include <format>

namespace eliz::lsp {
    namespace {
        int hex_digit(char c) {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        bool is_unreserved(unsigned char c) {
            return std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '/';
        }

        // The byte offset of a 1-based line and byte column, kept inside the text
        std::size_t offset_of(std::string_view text, std::uint32_t line, std::uint32_t column) {
            std::size_t offset = 0;
            for (std::uint32_t at = 1; at < line && offset < text.size(); ++offset)
                if (text[offset] == '\n') ++at;
            return std::min(text.size(), offset + (column > 0 ? column - 1 : 0));
        }

        // A UTF-8 lead byte says how long its character is; one of 4 bytes is 2 UTF-16 units
        nlohmann::json position_at(std::string_view text, std::size_t offset) {
            int line = 0;
            int character = 0;
            for (std::size_t i = 0; i < offset; ++i) {
                const auto byte = static_cast<unsigned char>(text[i]);
                if (byte == '\n') {
                    ++line;
                    character = 0;
                } else if ((byte & 0xC0) != 0x80) {
                    character += byte >= 0xF0 ? 2 : 1; // continuation bytes don't count
                }
            }
            return {{"line", line}, {"character", character}};
        }
    } // namespace

    std::filesystem::path path_of(std::string_view uri) {
        constexpr std::string_view scheme = "file://";
        if (uri.starts_with(scheme)) uri.remove_prefix(scheme.size());
        std::string decoded;
        for (std::size_t i = 0; i < uri.size(); ++i) {
            if (uri[i] == '%' && i + 2 < uri.size() && hex_digit(uri[i + 1]) >= 0 && hex_digit(uri[i + 2]) >= 0) {
                decoded += static_cast<char>(hex_digit(uri[i + 1]) * 16 + hex_digit(uri[i + 2]));
                i += 2;
            } else {
                decoded += uri[i];
            }
        }
#if ELIZ_OS_WINDOWS
        if (decoded.size() > 2 && decoded[0] == '/' && decoded[2] == ':') decoded.erase(0, 1); // /c:/x is c:/x
#endif
        return std::filesystem::path(decoded).lexically_normal();
    }

    std::string uri_of(const std::filesystem::path &path) {
        std::string text = std::filesystem::absolute(path).generic_string();
        if (!text.starts_with('/')) text.insert(0, "/"); // c:/x is /c:/x
        std::string uri = "file://";
        for (const char c : text) {
            const auto byte = static_cast<unsigned char>(c);
            if (is_unreserved(byte)) uri += c;
            else uri += std::format("%{:02X}", byte);
        }
        return uri;
    }

    nlohmann::json whole_range(std::string_view text) {
        return {{"start", position_at(text, 0)}, {"end", position_at(text, text.size())}};
    }

    std::size_t offset_of(std::string_view text, const nlohmann::json &position) {
        const int line = position.value("line", 0);
        const int character = position.value("character", 0);
        std::size_t offset = 0;
        for (int at = 0; at < line && offset < text.size(); ++offset)
            if (text[offset] == '\n') ++at;
        for (int counted = 0; counted < character && offset < text.size() && text[offset] != '\n';) {
            const auto byte = static_cast<unsigned char>(text[offset]);
            const std::size_t length = byte >= 0xF0 ? 4 : byte >= 0xE0 ? 3 : byte >= 0xC0 ? 2 : 1;
            counted += length == 4 ? 2 : 1;
            offset = std::min(text.size(), offset + length);
        }
        return offset;
    }

    nlohmann::json range_of(const SourceLocation &location, std::string_view text) {
        const std::size_t start = offset_of(text, location.line, location.column);
        const std::size_t end = std::min(text.size(), start + location.length);
        return {{"start", position_at(text, start)}, {"end", position_at(text, end)}};
    }
} // namespace eliz::lsp

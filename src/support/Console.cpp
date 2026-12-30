#include "Console.h"
#include "Platform.h"
#include "String.h"

#include <cstdlib>
#include <iostream>
#include <string>

#if ELIZ_OS_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #define NOMINMAX
    #include <windows.h>
    #ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING // missing from older MinGW headers
        #define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
    #endif
#elif ELIZ_OS_POSIX
    #include <unistd.h>
#endif

namespace eliz::console {
    namespace {
        std::string strip_ansi(std::string_view text) {
            std::string out;
            out.reserve(text.size());
            for (std::size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '\x1b' && i + 1 < text.size() && text[i + 1] == '[') {
                    i += 2;
                    while (i < text.size() && !(text[i] >= '@' && text[i] <= '~'))
                        ++i;
                    continue;
                }
                out += text[i];
            }
            return out;
        }

#if ELIZ_OS_WINDOWS
        bool windows_console_supports_ansi(DWORD std_handle) {
            HANDLE handle = GetStdHandle(std_handle);
            DWORD mode = 0;
            if (handle == nullptr || handle == INVALID_HANDLE_VALUE || !GetConsoleMode(handle, &mode))
                return false;

            if (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING)
                return true;
            return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0; // fails before Windows 10
        }
#else
        bool posix_terminal_supports_ansi(int fd) {
            if (!isatty(fd))
                return false;
            const char *term = std::getenv("TERM");
            return !(term && std::string_view(term) == "dumb");
        }
#endif

        bool detect_colour(Stream stream) {
            const char *no_colour = std::getenv("NO_COLOR"); // https://no-color.org
            if (no_colour && no_colour[0] != '\0')
                return false;
#if ELIZ_OS_WINDOWS
            return windows_console_supports_ansi(stream == Stream::Err ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
#else
            return posix_terminal_supports_ansi(stream == Stream::Err ? STDERR_FILENO : STDOUT_FILENO);
#endif
        }

        bool ascii_forced = false; // --ascii

        // Whether box-drawing characters like ╭ and ━ will show up, not as garbage.
        bool detect_unicode() {
            const char *ascii = std::getenv("ELIZ_ASCII");
            if (ascii && ascii[0] != '\0' && std::string_view(ascii) != "0") return false;

#if ELIZ_OS_WINDOWS
            // A console shows UTF-8 only after switching to it. Output to a file or pipe is just bytes,
            // so UTF-8 is fine there.
            DWORD mode = 0;
            const bool is_console = GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode) ||
                                    GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode);
            if (!is_console) return true;
            return SetConsoleOutputCP(CP_UTF8) != 0;
#else
            const char *term = std::getenv("TERM");
            if (term && std::string_view(term) == "dumb") return false;

            // The first of these that is set decides, the same order the C library uses.
            for (const char *variable : {"LC_ALL", "LC_CTYPE", "LANG"}) {
                const char *value = std::getenv(variable);
                if (!value || value[0] == '\0') continue;

                const std::string locale = to_lower(value);
                return locale.find("utf-8") != std::string::npos || locale.find("utf8") != std::string::npos;
            }
            return false; // nothing set means the plain "C" locale, which is ASCII
#endif
        }

        std::ostream &stream_of(Stream stream) { return stream == Stream::Err ? std::cerr : std::cout; }
    } // namespace

    void force_ascii() { ascii_forced = true; }

    bool supports_unicode() {
        static const bool supported = detect_unicode();
        return supported && !ascii_forced;
    }

    bool supports_colour(Stream stream) {
        static const bool out_supported = detect_colour(Stream::Out);
        static const bool err_supported = detect_colour(Stream::Err);
        return stream == Stream::Err ? err_supported : out_supported;
    }

    std::string colourise(std::string_view text, Colour colour, TextStyle style) {
        std::string out = "\x1b[";
        if (style != TextStyle::Normal) {
            out += std::to_string(ansi_code(style));
            out += ';';
        }
        out += std::to_string(ansi_code(colour));
        out += 'm';
        out += text;
        out += "\x1b[0m";
        return out;
    }

    void print(Stream stream, std::string_view text, Colour colour, TextStyle style) {
        print(stream, colourise(text, colour, style));
    }

    void print(Stream stream, std::string_view text) {
        supports_unicode(); // the first call switches a Windows console to UTF-8, before anything is printed
        if (supports_colour(stream))
            stream_of(stream) << text;
        else
            stream_of(stream) << strip_ansi(text);
    }

    void print(std::string_view text, Colour colour, TextStyle style) { print(Stream::Out, text, colour, style); }

    void print(std::string_view text) { print(Stream::Out, text); }
} // namespace eliz::console

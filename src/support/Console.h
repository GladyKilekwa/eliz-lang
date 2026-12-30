#pragma once

#include <string>
#include <string_view>

namespace eliz {
    // Order matters: Black..White are ANSI colours 0-7, each Bright* is the same colour + 8.
    enum class Colour : unsigned char {
        Black,
        Red,
        Green,
        Yellow,
        Blue,
        Magenta,
        Cyan,
        White,

        BrightBlack,
        BrightRed,
        BrightGreen,
        BrightYellow,
        BrightBlue,
        BrightMagenta,
        BrightCyan,
        BrightWhite,

        Default,
    };

    constexpr int ansi_code(Colour colour) {
        const auto n = static_cast<int>(colour);
        if (colour == Colour::Default)
            return 39;
        return n < 8 ? 30 + n : 90 + (n - 8);
    }

    // For SetConsoleTextAttribute. Windows orders colours differently from ANSI (blue = 1, red = 4).
    constexpr unsigned short windows_attribute(Colour colour) {
        constexpr unsigned short base[8] = {0, 4, 2, 6, 1, 5, 3, 7};
        if (colour == Colour::Default)
            return 7;
        const auto n = static_cast<int>(colour);
        return n < 8 ? base[n] : base[n - 8] | 8; // 8 = FOREGROUND_INTENSITY
    }

    enum class TextStyle : unsigned char {
        Normal,
        Bold,
        Dim,
        Italic,
        Underline,
        Inverse, // swaps the text and background colours
    };

    constexpr int ansi_code(TextStyle style) {
        switch (style) {
            case TextStyle::Normal:
                return 0;
            case TextStyle::Bold:
                return 1;
            case TextStyle::Dim:
                return 2;
            case TextStyle::Italic:
                return 3;
            case TextStyle::Underline:
                return 4;
            case TextStyle::Inverse:
                return 7;
        }
        return 0;
    }

    // Errors, warnings and progress go to Err, so `eliz build > out.txt` still shows them.
    enum class Stream : unsigned char {
        Out,
        Err,
    };

    namespace console {
        std::string colourise(std::string_view text, Colour colour, TextStyle style = TextStyle::Normal);

        void print(Stream stream, std::string_view text, Colour colour, TextStyle style = TextStyle::Normal);
        void print(Stream stream, std::string_view text); // strips colour codes if the stream can't show them

        void print(std::string_view text, Colour colour, TextStyle style = TextStyle::Normal);
        void print(std::string_view text);

        bool supports_colour(Stream stream);

        // Whether characters like ╭ ━ │ will display. When not, use plain ASCII instead.
        bool supports_unicode();
        void force_ascii(); // for --ascii: supports_unicode() is false from now on
    } // namespace console
} // namespace eliz

#include "cpptui/text.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

using namespace std::string_view_literals;

struct Example {
    std::string_view input;
    std::string_view glyph;
    int              columns;
    std::string_view tail;
};

constexpr std::string_view kReplacement = "\uFFFD";
constexpr std::array       kCases{
    Example{.input = "", .glyph = "", .columns = 0, .tail = ""},
    Example{.input = "abc", .glyph = "a", .columns = 1, .tail = "bc"},
    Example{.input = "汉字", .glyph = "汉", .columns = 2, .tail = "字"},
    Example{.input = "𠀀末", .glyph = "𠀀", .columns = 2, .tail = "末"},
    Example{.input = "ＡB", .glyph = "Ａ", .columns = 2, .tail = "B"},
    Example{.input = "e\u0301\u0327!", .glyph = "e\u0301\u0327", .columns = 1, .tail = "!"},
    Example{.input = "か\u3099!", .glyph = "か\u3099", .columns = 2, .tail = "!"},
    Example{.input = "🙂!", .glyph = "🙂", .columns = 2, .tail = "!"},
    Example{.input = "❤️!", .glyph = "❤️", .columns = 2, .tail = "!"},
    Example{.input = "1️⃣!", .glyph = "1️⃣", .columns = 2, .tail = "!"},
    Example{.input = "👩🏽‍💻!", .glyph = "👩🏽‍💻", .columns = 2, .tail = "!"},
    Example{
        .input   = "👨‍👩‍👧‍👦!",
        .glyph   = "👨‍👩‍👧‍👦",
        .columns = 2,
        .tail    = "!",
    },
    Example{.input = "🏳️‍🌈!", .glyph = "🏳️‍🌈", .columns = 2, .tail = "!"},
    Example{.input = "🇨🇳🇫🇷", .glyph = "🇨🇳", .columns = 2, .tail = "🇫🇷"},
    Example{.input = "👩\u200D\x1B", .glyph = "👩", .columns = 2, .tail = "\u200D\x1B"},
    Example{.input = "\u200D!", .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\u0301!", .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\0!"sv, .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\x1B[31m", .glyph = kReplacement, .columns = 1, .tail = "[31m"},
    Example{.input = "\r\n", .glyph = kReplacement, .columns = 1, .tail = "\n"},
    Example{.input = "\n!", .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\x7F!", .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\xC2\x9B!", .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\x80!", .glyph = kReplacement, .columns = 1, .tail = "!"},
    Example{.input = "\xC0\xAF", .glyph = kReplacement, .columns = 1, .tail = "\xAF"},
    Example{.input = "\xE2!X", .glyph = kReplacement, .columns = 1, .tail = "!X"},
    Example{.input = "\xF0\x9F", .glyph = kReplacement, .columns = 1, .tail = "\x9F"},
    Example{.input = "\xED\xA0\x80", .glyph = kReplacement, .columns = 1, .tail = "\xA0\x80"},
    Example{
        .input   = "\xF4\x90\x80\x80",
        .glyph   = kReplacement,
        .columns = 1,
        .tail    = "\x90\x80\x80",
    },
};

}  // namespace

int main() {
    for (std::size_t i = 0; i < kCases.size(); ++i) {
        const auto& example   = kCases[i];
        auto        remaining = example.input;
        const auto  kActual   = cpptui::NextGlyph(remaining);
        if (kActual.text != example.glyph || kActual.columns != example.columns ||
            remaining != example.tail) {
            std::cerr << "NextGlyph failed at case " << i << '\n';
            return EXIT_FAILURE;
        }
    }
    constexpr std::string_view kNarrowSymbols = "┌─┐▄▀⠿◆◉►●▌…";
    constexpr int              kSymbolCount   = 12;
    constexpr int              kMixedWidth    = 8;
    if (cpptui::TextWidth("") != 0 || cpptui::TextWidth(kNarrowSymbols) != kSymbolCount ||
        cpptui::TextWidth("A汉e\u0301👩🏽‍💻🇨🇳") != kMixedWidth) {
        std::cerr << "TextWidth failed\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

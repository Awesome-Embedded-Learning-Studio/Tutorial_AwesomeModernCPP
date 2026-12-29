#include "cpptui/text.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace cpptui {
namespace {

constexpr char32_t kJoiner     = U'\u200D';
constexpr char32_t kEmojiStyle = U'\uFE0F';
constexpr char32_t kKeycap     = U'\u20E3';

struct CodePoint {
    char32_t    value;
    std::size_t bytes;
};

using CodeRange = std::pair<char32_t, char32_t>;

bool in_range(char32_t value, CodeRange range) {
    return range.first <= value && value <= range.second;
}

// 按序列长度索引，拒绝用更多字节表示本可短写的码点。
constexpr std::array kMinimum            = {0U, 0U, 0x80U, 0x800U, 0x10000U};
constexpr auto       kMinMultibyteLength = 2U;
constexpr auto       kAsciiMask          = 0x7FU;
constexpr auto       kContinuationMask   = 0xC0U;
constexpr auto       kContinuationPrefix = 0x80U;
constexpr auto       kPayloadMask        = 0x3FU;
constexpr auto       kPayloadBits        = 6U;
constexpr auto       kUnicodeMax         = 0x10FFFFU;
constexpr CodeRange  kSurrogates{0xD800U, 0xDFFFU};

// 调用者保证输入非空。坏序列只跳过首字节，避免吞掉后面的有效字符。
// NUL 本来就要替换，所以非法字节可以走同一条路径。
CodePoint decode(std::string_view text) {
    constexpr CodePoint kInvalid{.value = U'\0', .bytes = 1};
    const auto          kLead = static_cast<unsigned char>(text.front());
    if (kLead <= kAsciiMask) {
        return {.value = kLead, .bytes = 1};
    }
    const auto kLength = static_cast<std::size_t>(std::countl_one(kLead));
    if (kLength < kMinMultibyteLength || kLength >= kMinimum.size() || kLength > text.size()) {
        return kInvalid;
    }
    char32_t value = kLead & (kAsciiMask >> kLength);
    for (std::size_t i = 1; i < kLength; ++i) {
        const auto kByte = static_cast<unsigned char>(text[i]);
        if ((kByte & kContinuationMask) != kContinuationPrefix) {
            return kInvalid;
        }
        value = (value << kPayloadBits) | (kByte & kPayloadMask);
    }
    if (value < kMinimum[kLength] || value > kUnicodeMax || in_range(value, kSurrogates)) {
        return kInvalid;
    }
    return {.value = value, .bytes = kLength};
}

bool is_control(char32_t value) {
    constexpr CodeRange kDelAndC1{U'\x7F', U'\x9F'};
    constexpr CodeRange kZeroWidth{U'\u200B', U'\u200F'};
    constexpr CodeRange kSeparatorsAndBidi{U'\u2028', U'\u202E'};
    constexpr CodeRange kInvisibleFormat{U'\u2060', U'\u206F'};
    constexpr char32_t  kSoftHyphen       = U'\u00AD';
    constexpr char32_t  kArabicLetterMark = U'\u061C';
    constexpr char32_t  kByteOrderMark    = U'\uFEFF';
    return value < U' ' || in_range(value, kDelAndC1) || in_range(value, kZeroWidth) ||
           in_range(value, kSeparatorsAndBidi) || in_range(value, kInvisibleFormat) ||
           value == kSoftHyphen || value == kArabicLetterMark || value == kByteOrderMark;
}

bool is_mark(char32_t value) {
    constexpr CodeRange kDiacritics{U'\u0300', U'\u036F'};
    constexpr CodeRange kExtended{U'\u1AB0', U'\u1AFF'};
    constexpr CodeRange kSupplement{U'\u1DC0', U'\u1DFF'};
    constexpr CodeRange kSymbolMarks{U'\u20D0', U'\u20FF'};
    constexpr CodeRange kKanaVoicing{U'\u3099', U'\u309A'};
    constexpr CodeRange kVariationSelectors{U'\uFE00', U'\uFE0F'};
    constexpr CodeRange kHalfMarks{U'\uFE20', U'\uFE2F'};
    return in_range(value, kDiacritics) || in_range(value, kExtended) ||
           in_range(value, kSupplement) || in_range(value, kSymbolMarks) ||
           in_range(value, kKanaVoicing) || in_range(value, kVariationSelectors) ||
           in_range(value, kHalfMarks);
}

bool is_regional_indicator(char32_t value) {
    return in_range(value, {U'🇦', U'🇿'});
}

bool is_skin_tone(char32_t value) {
    return in_range(value, {U'🏻', U'🏿'});
}

constexpr CodeRange kPictographs{U'\U0001F300', U'\U0001FAFF'};

bool is_emoji_base(char32_t value) {
    constexpr CodeRange kSymbolsAndDingbats{U'\u2600', U'\u27BF'};
    return in_range(value, kPictographs) || in_range(value, kSymbolsAndDingbats);
}

bool is_wide(char32_t value) {
    constexpr CodeRange           kHangulInitials{U'\u1100', U'\u115F'};
    constexpr CodeRange           kCjkAndYi{U'\u2E80', U'\uA4CF'};
    constexpr CodeRange           kHangulSyllables{U'\uAC00', U'\uD7A3'};
    constexpr CodeRange           kCompatibilityIdeographs{U'\uF900', U'\uFAFF'};
    constexpr CodeRange           kVerticalForms{U'\uFE10', U'\uFE19'};
    constexpr CodeRange           kCompatibilityForms{U'\uFE30', U'\uFE6F'};
    constexpr CodeRange           kFullwidthChars{U'\uFF01', U'\uFF60'};
    constexpr CodeRange           kFullwidthSymbols{U'\uFFE0', U'\uFFE6'};
    constexpr CodeRange           kSupplementaryIdeographs{U'\U00020000', U'\U0003FFFD'};
    // 框线、方块和盲文默认占一列。下面这些常见图标按两列计算。
    constexpr std::u32string_view kWideSymbols =
        U"⌚⌛〈〉⏩⏪⏫⏬⏰⏳◽◾☔☕♿⚓⚡⚪⚫⚽⚾⛄⛅⛎⛔⛪⛲⛳⛵⛺⛽✅✊✋✨❌❎❓❔❕❗➕➖➗"
        U"➰➿⬛⬜⭐⭕";
    if (value < kHangulInitials.first) {
        return false;
    }
    return in_range(value, kHangulInitials) || in_range(value, kCjkAndYi) ||
           in_range(value, kHangulSyllables) || in_range(value, kCompatibilityIdeographs) ||
           in_range(value, kVerticalForms) || in_range(value, kCompatibilityForms) ||
           in_range(value, kFullwidthChars) || in_range(value, kFullwidthSymbols) ||
           in_range(value, kPictographs) || in_range(value, kSupplementaryIdeographs) ||
           in_range(value, {U'♈', U'♓'}) || kWideSymbols.contains(value);
}

// 只有连接符两侧都是图形时才合并，避免把控制字符或普通文本带入字素。
bool consume_joined_emoji(std::string_view& text, std::size_t joiner_bytes) {
    const auto kSuffix = text.substr(joiner_bytes);
    if (kSuffix.empty()) {
        return false;
    }
    const auto kNext = decode(kSuffix);
    if (!is_emoji_base(kNext.value) || is_skin_tone(kNext.value)) {
        return false;
    }
    text.remove_prefix(joiner_bytes + kNext.bytes);
    return true;
}

int consume_suffix(std::string_view& text, char32_t base) {
    const bool kEmoji  = is_emoji_base(base);
    int        columns = is_wide(base) ? kWideColumns : kNarrowColumns;
    while (!text.empty()) {
        const auto kNext = decode(text);
        if (is_regional_indicator(base) && is_regional_indicator(kNext.value)) {
            text.remove_prefix(kNext.bytes);
            return kWideColumns;
        }
        if (kEmoji && kNext.value == kJoiner && consume_joined_emoji(text, kNext.bytes)) {
            columns = kWideColumns;
            continue;
        }
        if (!is_mark(kNext.value) && !(kEmoji && is_skin_tone(kNext.value))) {
            break;
        }
        if (kNext.value == kEmojiStyle || kNext.value == kKeycap || is_skin_tone(kNext.value)) {
            columns = kWideColumns;
        }
        text.remove_prefix(kNext.bytes);
    }
    return columns;
}

}  // namespace

Glyph NextGlyph(std::string_view& remaining) {
    if (remaining.empty()) {
        return {};
    }
    const auto kOriginal = remaining;
    const auto kFirst    = decode(remaining);
    remaining.remove_prefix(kFirst.bytes);
    if (is_control(kFirst.value) || is_mark(kFirst.value) || is_skin_tone(kFirst.value)) {
        return {.text = "\uFFFD", .columns = kNarrowColumns};
    }
    const int kColumns = consume_suffix(remaining, kFirst.value);
    return {
        .text    = std::string(kOriginal.substr(0, kOriginal.size() - remaining.size())),
        .columns = kColumns,
    };
}

int TextWidth(std::string_view text) {
    constexpr int kLimit = std::numeric_limits<int>::max();
    int           width  = 0;
    while (!text.empty()) {
        const int kColumns = NextGlyph(text).columns;
        if (width > kLimit - kColumns) {
            return kLimit;
        }
        width += kColumns;
    }
    return width;
}

}  // namespace cpptui

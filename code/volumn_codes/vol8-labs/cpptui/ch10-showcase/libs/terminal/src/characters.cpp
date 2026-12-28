#include <array>
#include <bit>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "cpptui/event.hpp"
#include "decoder.hpp"

namespace cpptui {
namespace {

constexpr char32_t kInterrupt          = U'\x03';
constexpr char32_t kEscape             = U'\x1b';
constexpr char32_t kDeleteByte         = U'\x7f';
constexpr char32_t kLastControl        = U'\x9f';
constexpr char32_t kHighStart          = 0xD800U;
constexpr char32_t kLowStart           = 0xDC00U;
constexpr char32_t kLowEnd             = 0xDFFFU;
constexpr char32_t kSupplementaryStart = 0x10000U;
constexpr char32_t kUnicodeMax         = 0x10FFFFU;
constexpr unsigned kSurrogateBits      = 10U;

// 按后续字节数索引。同一个码点只接受最短编码，避免控制字符以长编码混入文本。
constexpr std::array kMinimum      = {0U, 0x80U, 0x800U, 0x10000U};
constexpr std::array kPrefix       = {0U, 0xC0U, 0xE0U, 0xF0U};
constexpr unsigned   kAsciiMask    = 0x7FU;
constexpr unsigned   kContinuation = 0x80U;
constexpr unsigned   kPayloadMask  = 0x3FU;
constexpr unsigned   kPayloadBits  = 6U;

std::string encode(char32_t value) {
    std::size_t tails = 0;
    while (tails + 1 < kMinimum.size() && value >= kMinimum[tails + 1]) {
        ++tails;
    }
    std::string bytes(tails + 1, '\0');
    for (auto index = tails; index > 0; --index) {
        bytes[index] = static_cast<char>(kContinuation | (value & kPayloadMask));
        value >>= kPayloadBits;
    }
    bytes.front() = static_cast<char>(kPrefix[tails] | value);
    return bytes;
}

std::optional<Event> character(char32_t value) {
    switch (value) {
    case kInterrupt:
        return Key::kQuit;
    case kEscape:
        return Key::kCancel;
    case U'\t':
        return Key::kTab;
    case U'\r':
    case U'\n':
        return Key::kToggle;
    case U'\b':
    case kDeleteByte:
        return Key::kBackspace;
    default:
        break;
    }
    if (value < U' ' || (value > kDeleteByte && value <= kLastControl) ||
        (value >= kHighStart && value <= kLowEnd) || value > kUnicodeMax) {
        return std::nullopt;
    }
    return TextInput{.text = encode(value)};
}

}  // namespace

std::optional<Event> Utf8Input::push(unsigned char byte) {
    const auto kOnes = static_cast<std::size_t>(std::countl_one(byte));
    if (kOnes == 1) {
        if (remaining_ == 0) {
            return std::nullopt;
        }
        value_ = (value_ << kPayloadBits) | (byte & kPayloadMask);
        --remaining_;
        return remaining_ == 0 && value_ >= minimum_ ? character(value_) : std::nullopt;
    }

    // 遇到新首字节就丢弃上一个残缺码点，不能吞掉紧随其后的有效输入。
    remaining_ = 0;
    if (kOnes == 0) {
        return character(byte);
    }
    if (kOnes <= kMinimum.size()) {
        remaining_ = kOnes - 1;
        minimum_   = kMinimum[remaining_];
        value_     = byte & (kAsciiMask >> kOnes);
    }
    return std::nullopt;
}

std::optional<Event> Utf16Input::push(char16_t unit) {
    const char32_t kHigh = std::exchange(high_, u'\0');
    const char32_t kUnit = unit;
    if (kUnit >= kHighStart && kUnit < kLowStart) {
        high_ = unit;
        return std::nullopt;
    }
    if (kHigh != 0 && kUnit >= kLowStart && kUnit <= kLowEnd) {
        const auto kOffset = ((kHigh - kHighStart) << kSurrogateBits) | (kUnit - kLowStart);
        return character(kSupplementaryStart + kOffset);
    }
    return character(kUnit);
}

}  // namespace cpptui

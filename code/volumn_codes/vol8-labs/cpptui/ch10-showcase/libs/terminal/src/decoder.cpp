#include "decoder.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui {
namespace {

constexpr char             kEscape        = '\x1b';
constexpr char             kFirstFinal    = '@';
constexpr char             kLastFinal     = '~';
constexpr std::string_view kMousePrefix   = "\x1b[<";
constexpr unsigned         kMouseShift    = 4U;
constexpr unsigned         kMouseAlt      = 8U;
constexpr unsigned         kMouseCtrl     = 16U;
constexpr unsigned         kMouseMotion   = 32U;
constexpr unsigned         kNoButton      = 3U;
constexpr unsigned         kWheelUp       = 64U;
constexpr unsigned         kWheelDown     = 65U;
// 三个十进制 int 即使写到最大位数，加上分隔符也能放下。
constexpr std::size_t      kSequenceLimit = 40;

// 光标键在普通模式和应用模式下使用不同前缀，部分终端则发送数字加波浪号。
constexpr auto kKeys = std::to_array<std::pair<std::string_view, Key>>({
    {"\x1b[A", Key::kUp},      {"\x1bOA", Key::kUp},        {"\x1b[B", Key::kDown},
    {"\x1bOB", Key::kDown},    {"\x1b[C", Key::kRight},     {"\x1bOC", Key::kRight},
    {"\x1b[D", Key::kLeft},    {"\x1bOD", Key::kLeft},      {"\x1b[H", Key::kHome},
    {"\x1bOH", Key::kHome},    {"\x1b[1~", Key::kHome},     {"\x1b[7~", Key::kHome},
    {"\x1b[F", Key::kEnd},     {"\x1bOF", Key::kEnd},       {"\x1b[4~", Key::kEnd},
    {"\x1b[8~", Key::kEnd},    {"\x1b[Z", Key::kBackTab},   {"\x1b[3~", Key::kDelete},
    {"\x1b[5~", Key::kPageUp}, {"\x1b[6~", Key::kPageDown}, {"\x1bOQ", Key::kTheme},
    {"\x1b[12~", Key::kTheme}, {"\x1b[[B", Key::kTheme},
});

bool read_field(std::string_view& fields, int& value, char delimiter) {
    if (fields.empty() || fields.front() == '-') {
        return false;
    }
    const auto* const kBegin  = fields.data();
    const auto* const kEnd    = kBegin + fields.size();
    const auto        kResult = std::from_chars(kBegin, kEnd, value);
    if (kResult.ec != std::errc{} || kResult.ptr == kEnd || *kResult.ptr != delimiter) {
        return false;
    }
    fields.remove_prefix(static_cast<std::size_t>(kResult.ptr - kBegin) + 1);
    return true;
}

std::optional<PointerAction> mouse_action(unsigned button, char final_byte) {
    button &= ~(kMouseShift | kMouseAlt | kMouseCtrl);
    if (button == 0) {
        return final_byte == 'M' ? PointerAction::kPress : PointerAction::kRelease;
    }
    if (final_byte != 'M') {
        return std::nullopt;
    }
    switch (button) {
    case kMouseMotion:
        return PointerAction::kMove;
    case kMouseMotion | kNoButton:
        return PointerAction::kHover;
    case kWheelUp:
        return PointerAction::kScrollUp;
    case kWheelDown:
        return PointerAction::kScrollDown;
    default:
        return std::nullopt;
    }
}

std::optional<Event> decode_mouse(std::string_view fields) {
    const char kFinal = fields.back();
    int        button{};
    Point      position;
    if ((kFinal != 'M' && kFinal != 'm') || !read_field(fields, button, ';') ||
        !read_field(fields, position.column, ';') || !read_field(fields, position.row, kFinal) ||
        !fields.empty() || position.column == 0 || position.row == 0) {
        return std::nullopt;
    }
    --position.column;
    --position.row;
    const auto kAction = mouse_action(static_cast<unsigned>(button), kFinal);
    if (!kAction) {
        return std::nullopt;
    }
    return Pointer{.action = *kAction, .position = position};
}

std::optional<Event> decode_sequence(std::string_view sequence) {
    if (sequence.starts_with(kMousePrefix)) {
        return decode_mouse(sequence.substr(kMousePrefix.size()));
    }
    for (const auto& [kCode, kKey] : kKeys) {
        if (kCode == sequence) {
            return kKey;
        }
    }
    return std::nullopt;
}

}  // namespace

void Decoder::consume(char byte) {
    if (pending_escape() && byte != '[' && byte != 'O') {
        expire_sequence();
    }
    // 新的控制键要能打断残缺的鼠标报告，例如 Ctrl+C 不能被残包吃掉。
    if (byte == kEscape) {
        characters_ = {};
        sequence_   = kEscape;
        return;
    }
    const auto kByte = static_cast<unsigned char>(byte);
    if (sequence_.empty() || kByte < ' ') {
        sequence_.clear();
        if (auto event = characters_.push(kByte)) {
            ready_.push_back(std::move(*event));
        }
        return;
    }
    // Linux 控制台的 F2 以两个方括号开头，第二个方括号不表示结束。
    const bool kLinuxPrefix = sequence_ == "\x1b[" && byte == '[';
    const bool kFinal =
        !pending_escape() && !kLinuxPrefix && byte >= kFirstFinal && byte <= kLastFinal;
    // 多存一个字节标记溢出，随后一直丢弃到序列结束。
    if (sequence_.size() <= kSequenceLimit) {
        sequence_ += byte;
    }
    if (!kFinal) {
        return;
    }
    if (sequence_.size() <= kSequenceLimit) {
        if (auto event = decode_sequence(sequence_)) {
            ready_.push_back(std::move(*event));
        }
    }
    sequence_.clear();
}

void Decoder::push(std::string_view bytes) {
    for (const char kByte : bytes) {
        consume(kByte);
    }
}

std::optional<Event> Decoder::pop() {
    if (ready_.empty()) {
        return std::nullopt;
    }
    auto event = std::move(ready_.front());
    ready_.pop_front();
    return event;
}

bool Decoder::pending_escape() const {
    return sequence_ == "\x1b";
}

bool Decoder::pending_sequence() const {
    return !sequence_.empty();
}

void Decoder::expire_sequence() {
    // 只有单独的 Esc 是按键。超时清理控制序列，但保留未读完的 UTF-8 码点。
    if (pending_escape()) {
        ready_.emplace_back(Key::kCancel);
    }
    sequence_.clear();
}

}  // namespace cpptui

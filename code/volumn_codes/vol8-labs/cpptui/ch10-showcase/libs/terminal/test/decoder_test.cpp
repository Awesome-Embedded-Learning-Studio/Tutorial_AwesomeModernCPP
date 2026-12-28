#include "decoder.hpp"

#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>
#include <variant>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"

namespace {

using cpptui::Decoder;
using cpptui::Event;
using cpptui::Key;
using cpptui::Point;
using cpptui::Pointer;
using cpptui::PointerAction;
using cpptui::TextInput;

void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::cerr << "Decoder check failed at line " << location.line() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void check_key(Decoder& decoder, Key expected) {
    const auto        kEvent = decoder.pop();
    const auto* const kKey   = kEvent ? std::get_if<Key>(&*kEvent) : nullptr;
    check(kKey != nullptr && *kKey == expected);
}

void check_pointer(Decoder& decoder, PointerAction action, Point position) {
    const auto        kEvent   = decoder.pop();
    const auto* const kPointer = kEvent ? std::get_if<Pointer>(&*kEvent) : nullptr;
    check(kPointer != nullptr && kPointer->action == action && kPointer->position == position);
}

void check_text(const std::optional<Event>& event, std::string_view expected) {
    const auto* const kText = event ? std::get_if<TextInput>(&*event) : nullptr;
    check(kText != nullptr && kText->text == expected);
}

void keyboard() {
    Decoder decoder;
    decoder.push("\x1b[A\x1b[B\x1bOC\x1bOD\r\n\x03\t\x1b[Z\b\x7f");
    decoder.push("\x1b[H\x1bOF\x1b[1~\x1b[4~\x1b[3~\x1b[5~\x1b[6~");
    decoder.push("\x1bOQ\x1b[12~\x1b[[B");
    for (const auto kKey : {
             Key::kUp,        Key::kDown,   Key::kRight,    Key::kLeft,    Key::kToggle,
             Key::kToggle,    Key::kQuit,   Key::kTab,      Key::kBackTab, Key::kBackspace,
             Key::kBackspace, Key::kHome,   Key::kEnd,      Key::kHome,    Key::kEnd,
             Key::kDelete,    Key::kPageUp, Key::kPageDown, Key::kTheme,   Key::kTheme,
             Key::kTheme,
         }) {
        check_key(decoder, kKey);
    }
    decoder.push("\x1b");
    check(decoder.pending_escape() && !decoder.pop());
    decoder.expire_sequence();
    check_key(decoder, Key::kCancel);
    decoder.push("\x1btTqQ ");
    check_key(decoder, Key::kCancel);
    for (const std::string_view kText : {"t", "T", "q", "Q", " "}) {
        check_text(decoder.pop(), kText);
    }
    check(!decoder.pop());
}

void split_utf8() {
    for (const std::string_view kText : {"é", "中", "\U0001F30D", "\u0301", "\u200D"}) {
        for (std::size_t split = 1; split < kText.size(); ++split) {
            Decoder decoder;
            decoder.push(kText.substr(0, split));
            check(!decoder.pop());
            // 转义序列超时不能清除尚未收全的文本。
            decoder.expire_sequence();
            decoder.push(kText.substr(split));
            check_text(decoder.pop(), kText);
            check(!decoder.pop());
        }
    }
    Decoder decoder;
    decoder.push("\x80\xff\xc0\x83\xed\xa0\x80\xf4\x90\x80\x80\xc2\x9b\xe5\x8dQ");
    decoder.push("\xe4\x1b[A\xb8\xad中");
    check_text(decoder.pop(), "Q");
    check_key(decoder, Key::kUp);
    check_text(decoder.pop(), "中");
    check(!decoder.pop());
}

void utf16() {
    cpptui::Utf16Input            input;
    constexpr std::u16string_view kPair = u"\U0001F30D";
    check(!input.push(kPair.front()));
    check_text(input.push(kPair.back()), "\U0001F30D");
    check(!input.push(kPair.back()));
    check(!input.push(kPair.front()));
    check_text(input.push(u'文'), "文");
    check_text(input.push(u'T'), "T");
    check_text(input.push(u' '), " ");
}

void mouse() {
    constexpr std::string_view kPress = "\x1b[<0;1;1M";
    for (std::size_t index = 0; index < kPress.size(); ++index) {
        Decoder decoder;
        decoder.push(kPress.substr(0, index));
        check(!decoder.pop());
        decoder.push(kPress.substr(index));
        decoder.push("\x1b[<32;18;24M\x1b[<0;18;24mt");
        constexpr Point kDestination{.column = 17, .row = 23};
        check_pointer(decoder, PointerAction::kPress, {});
        check_pointer(decoder, PointerAction::kMove, kDestination);
        check_pointer(decoder, PointerAction::kRelease, kDestination);
        check_text(decoder.pop(), "t");
        check(!decoder.pop());
    }
    Decoder decoder;
    decoder.push("\x1b[<35;1;1M\x1b[<64;1;1M\x1b[<65;1;1M\x1b[<80;1;1M");
    check_pointer(decoder, PointerAction::kHover, {});
    check_pointer(decoder, PointerAction::kScrollUp, {});
    check_pointer(decoder, PointerAction::kScrollDown, {});
    check_pointer(decoder, PointerAction::kScrollUp, {});
    check(!decoder.pop());
}

void malformed_input() {
    Decoder decoder;
    decoder.push("\x1b[<0;0;1M\x1b[<0;1;-1M\x1b[<0;;1M\x1b[<0;1;2147483648M");
    decoder.push("\x1b[<1;1;1M\x1b[<2;1;1m\x1b[<64;1;1m\x1b[<35;1;1m\x1b[99~");
    decoder.push("\x1b[<0;000000000000000000000000000000000000000000000001;1M");
    decoder.push("\x1b[<0;4;\x1b[D\x1b[<32;\x03");
    decoder.push("\x1b[<0;42;");
    decoder.expire_sequence();
    decoder.push("q");
    check_key(decoder, Key::kLeft);
    check_key(decoder, Key::kQuit);
    check_text(decoder.pop(), "q");
    check(!decoder.pop());
}

}  // namespace

int main() {
    keyboard();
    split_utf8();
    utf16();
    mouse();
    malformed_input();
}

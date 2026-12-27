#include <iostream>
#include <optional>
#include <string_view>
#include <variant>

#include "cpptui/event.hpp"
#include "decoder.hpp"

namespace {

void show(std::string_view encoding, const std::optional<cpptui::Event>& event) {
    const auto* const kText = event ? std::get_if<cpptui::TextInput>(&*event) : nullptr;
    std::cout << encoding << "：" << (kText != nullptr ? kText->text : "等待输入") << '\n';
}

}  // namespace

int main() {
    cpptui::Utf8Input utf8;
    show("UTF-8", utf8.push(0xE4));
    show("UTF-8", utf8.push(0xB8));
    show("UTF-8", utf8.push(0xAD));

    // 扩展汉字 U+20000 在 UTF-16 中占两个编码单元。
    cpptui::Utf16Input utf16;
    show("UTF-16", utf16.push(0xD840));
    show("UTF-16", utf16.push(0xDC00));
}

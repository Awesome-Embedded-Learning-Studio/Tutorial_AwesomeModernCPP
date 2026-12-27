#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

#include "cpptui/event.hpp"
#include "cpptui/terminal.hpp"

namespace {
using namespace cpptui;

bool keep_running(const std::optional<Event>& event) {
    if (!event) {
        return false;
    }
    const auto* const kKey = std::get_if<Key>(&*event);
    return kKey == nullptr || *kKey != Key::kQuit;
}

void show(std::string_view name, const std::optional<Event>& event) {
    std::cout << name << "：" << (keep_running(event) ? "继续" : "退出") << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    using namespace cpptui;
    const auto kArgs = std::span(argv, static_cast<std::size_t>(argc));
    if (kArgs.size() == 2 && std::string_view(kArgs[1]) == "--plain") {
        show("Tick", Tick{});
        show("回车", Key::kToggle);
        show("Ctrl+C", Key::kQuit);
        show("输入结束", std::nullopt);
        return EXIT_SUCCESS;
    }

    auto terminal = Terminal::open();
    if (!terminal) {
        std::cerr << "无法打开终端，请用 --plain 查看示例。\n";
        return EXIT_FAILURE;
    }
    if (!terminal->write("按键观察输入，Ctrl+C 退出\r\n")) {
        return EXIT_FAILURE;
    }
    while (const auto kEvent = terminal->next(std::chrono::milliseconds{1000})) {
        if (!keep_running(kEvent)) {
            break;
        }
        const bool kTick = std::holds_alternative<Tick>(*kEvent);
        if (!terminal->write(kTick ? "\r等待超时" : "\r收到事件")) {
            return EXIT_FAILURE;
        }
    }
}

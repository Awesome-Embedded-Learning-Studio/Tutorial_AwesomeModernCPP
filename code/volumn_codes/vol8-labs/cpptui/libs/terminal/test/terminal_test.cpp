#include "cpptui/terminal.hpp"

#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>
#include <utility>
#include <variant>

#include "cpptui/event.hpp"

namespace {

using cpptui::Event;
using cpptui::Key;
using cpptui::Terminal;
using cpptui::TextInput;
using cpptui::Tick;
using std::chrono::milliseconds;

constexpr int          kSkip         = 77;
constexpr std::size_t  kNameCapacity = 128;
constexpr milliseconds kFrame{5};
constexpr milliseconds kLongWait{500};

void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::cerr << "Terminal wait check failed at line " << location.line() << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void send_bytes(int master, std::string_view bytes) {
    check(std::cmp_equal(write(master, bytes.data(), bytes.size()), bytes.size()));
}

bool tick(const std::optional<Event>& event) {
    return event && std::holds_alternative<Tick>(*event);
}

bool text(const std::optional<Event>& event, std::string_view expected) {
    const auto* const kInput = event ? std::get_if<TextInput>(&*event) : nullptr;
    return kInput != nullptr && kInput->text == expected;
}

void check_wait(Terminal& terminal, int master) {
    check(tick(terminal.next(milliseconds::zero())));
    send_bytes(master, "Q ");
    check(text(terminal.next(milliseconds::zero()), "Q"));
    check(text(terminal.next(milliseconds::zero()), " "));

    send_bytes(master, "\xe4\xb8");
    check(tick(terminal.next(kFrame)));
    send_bytes(master, "\xad");
    check(text(terminal.next(), "中"));

    // 第一次等待的截止时间比 Esc 短。第二次等待仍应收到原来的 Esc。
    send_bytes(master, "\x1b");
    check(tick(terminal.next(kFrame)));
    const auto        kEvent = terminal.next(kLongWait);
    const auto* const kKey   = kEvent ? std::get_if<Key>(&*kEvent) : nullptr;
    check(kKey != nullptr && *kKey == Key::kCancel);
}

}  // namespace

int main() {
    // 只重定向测试进程的标准流，错误信息仍写到 CTest。部分容器没有挂载 devpts。
    const int kMaster = posix_openpt(O_RDWR | O_NOCTTY);
    if (kMaster < 0) {
        return kSkip;
    }
    check(grantpt(kMaster) == 0 && unlockpt(kMaster) == 0);
    std::array<char, kNameCapacity> name{};
    check(ptsname_r(kMaster, name.data(), name.size()) == 0);
    const int kSlave = open(name.data(), O_RDWR | O_NOCTTY);
    check(kSlave >= 0);
    check(dup2(kSlave, STDIN_FILENO) == STDIN_FILENO);
    check(dup2(kSlave, STDOUT_FILENO) == STDOUT_FILENO);
    close(kSlave);
    {
        auto terminal = Terminal::open();
        if (!terminal) {
            return EXIT_FAILURE;
        }
        check_wait(*terminal, kMaster);
    }
    close(kMaster);
}

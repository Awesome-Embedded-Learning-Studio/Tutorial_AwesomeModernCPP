#include "board.hpp"

#include <chrono>
#include <string>

#include "check.hpp"
#include "cpptui/event.hpp"

namespace {

using namespace cpptui;
using cpptui::test::Check;

void apply_snapshot() {
    demo::BoardStudio board({.columns = 88, .rows = 26});
    board.update(Key::kToggle);
    Check(board.frame().plain_text().contains("确认这份配置"), "preview");
    board.update(Key::kToggle);
    Check(board.interval().count() == 0, "cancel keeps idle loop");
    board.update(Key::kToggle);
    board.update(Key::kTab);
    board.update(Key::kToggle);
    Check(board.interval().count() > 0, "animation starts");
    constexpr int kMaxFrames = 24;
    for (int i = 0; i < kMaxFrames; ++i) {
        board.update(Tick{});
    }
    Check(board.frame().plain_text().contains("100%"), "progress reached 100 percent");
    Check(board.interval().count() == 0, "no animation while idle");
    board.update(Key::kToggle);
    Check(board.frame().plain_text().contains("上次应用的配置"), "open the floating record");
    board.update(Key::kCancel);
    board.update(Resize{.size = {.columns = 36, .rows = 10}});
    Check(board.frame().plain_text().contains("请放大至"), "small viewport");
    Check(!board.update(TextInput{.text = "q"}), "exit tiny screen");
}

void stop_and_edit() {
    demo::BoardStudio board({.columns = 68, .rows = 24});
    board.update(Key::kToggle);
    board.update(Key::kTab);
    board.update(Key::kToggle);
    board.update(Tick{});
    board.update(Key::kToggle);
    Check(board.interval().count() == 0 && board.frame().plain_text().contains("已停止"),
          "stop before replacing the saved copy");
    board.update(Key::kToggle);
    board.update(Key::kTab);
    board.update(Key::kToggle);
    board.update(Pointer{.action = PointerAction::kPress, .position = {.column = 16, .row = 6}});
    board.update(Pointer{.action = PointerAction::kRelease, .position = {.column = 16, .row = 6}});
    constexpr int kMaxFrames = 24;
    for (int i = 0; i < kMaxFrames; ++i) {
        board.update(Tick{});
    }
    Check(board.update(TextInput{.text = "q"}), "finishing must not steal focus");
    Check(board.frame().plain_text().contains("温度记录仪q"), "editor still receives input");
}

}  // namespace

int main() {
    apply_snapshot();
    stop_and_edit();
}

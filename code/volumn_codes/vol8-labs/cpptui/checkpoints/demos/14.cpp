#include <iostream>

#include "cpptui/controls.hpp"
#include "cpptui/event.hpp"

int main() {
    using namespace cpptui;
    Slider volume(100);
    volume.arrange({.width = 11, .height = 1});

    std::cout << "音量滑块（0 到 100）\n";
    volume.input(Pointer{.action = PointerAction::kPress, .position = {.column = 2}});
    std::cout << "按下 " << volume.value() << '\n';
    volume.input(Pointer{.action = PointerAction::kMove, .position = {.column = 5}});
    std::cout << "移动 " << volume.value() << '\n';
    volume.input(Pointer{.action = PointerAction::kRelease, .position = {.column = 7}});
    std::cout << "松开 " << volume.value() << '\n';

    volume.input(Pointer{.action = PointerAction::kPress, .position = {.column = 4}});
    volume.input(Pointer{.action = PointerAction::kMove, .position = {.column = 9}});
    std::cout << "再次拖动 " << volume.value() << '\n';
    volume.input(Key::kCancel);
    std::cout << "按 Esc 恢复到 " << volume.value() << '\n';

    CheckBox mute("静音");
    mute.input(Key::kToggle);
    std::cout << (mute.checked() ? "静音已开启" : "静音已关闭") << '\n';
}

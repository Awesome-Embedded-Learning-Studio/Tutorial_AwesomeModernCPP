#include "cpptui/desktop.hpp"

#include "check.hpp"
#include "cpptui/box.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/event.hpp"

int main() {
    using namespace cpptui;
    using cpptui::test::Check;
    Desktop     desk({.columns = 20, .rows = 4});
    const auto& first  = desk.root().add<CheckBox>(Length::fixed(1), "A");
    auto&       second = desk.root().add<CheckBox>(Length::fixed(1), "B");
    const auto& third  = desk.root().add<CheckBox>(Length::fixed(1), "C");
    Check(desk.focused() == &first, "start at A");
    desk.update(Key::kBackTab);
    Check(desk.focused() == &third, "Shift+Tab wraps from A to C");
    desk.update(Key::kTab);
    Check(desk.focused() == &first, "Tab wraps from C to A");
    second.enable(false);
    desk.update(Key::kTab);
    desk.update(Key::kToggle);
    Check(third.checked() && !first.checked() && !second.checked(), "skip disabled B");
    desk.update(Resize{.size = {}});
    desk.update(Key::kTab);
    Check(desk.focused() == nullptr, "no focus on a zero-size screen");
}

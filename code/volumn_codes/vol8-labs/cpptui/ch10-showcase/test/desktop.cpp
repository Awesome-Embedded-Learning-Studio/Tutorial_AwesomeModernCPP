#include "cpptui/desktop.hpp"

#include <memory>
#include <string>

#include "check.hpp"
#include "cpptui/box.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/window.hpp"

namespace {

using namespace cpptui;
using cpptui::test::Check;

constexpr Size kScreen{.columns = 60, .rows = 20};
constexpr Size kPopup{.columns = 24, .rows = 8};

Pointer mouse(PointerAction action, int column, int row) {
    return {.action = action, .position = {.column = column, .row = row}};
}

void layout() {
    Desktop desk({.columns = 25, .rows = 10});
    auto&   root = desk.root();
    root.padding(1, 1);
    const auto& title   = root.add<Label>(Length::fixed(1), "Title");
    auto&       columns = root.add<Box>(Length::flex(), Axis::kRow, 1);
    auto&       left    = columns.add<CheckBox>(Length::flex(1), "Left");
    auto&       right   = columns.add<CheckBox>(Length::flex(2), "Right");
    Check(title.bounds().height == 1 && left.bounds().height == 7, "fixed line above the body");
    Check(left.bounds().width == 7 && right.bounds().width == 15,
          "proportional columns and remainder");
    Check(right.bounds().left == 9, "left inset and column gap");
    Check(desk.focused() == &left, "default focus skips label");
    desk.update(Key::kBackTab);
    Check(desk.focused() == &right, "backwards focus wraps");
    right.enable(false);
    desk.update(Key::kTab);
    Check(desk.focused() == &left, "skip disabled sibling");
    desk.update(Resize{.size = {.columns = 1, .rows = 1}});
    Check(desk.focused() == nullptr, "empty controls are not interactive");
    desk.update(Resize{.size = kScreen});
    Check(desk.focused() == &left, "focus recovers after resize");
}

void nested_modal() {
    Desktop desk(kScreen);
    auto&   background = desk.root().add<CheckBox>(Length::fixed(1), "Background");
    auto&   outer      = desk.window("Tools", kPopup);
    auto&   dialog     = desk.window("Modal", kPopup, WindowKind::kModal);
    auto&   opener =
        outer.content().add<Button>(Length::fixed(1), "Open", [&] { desk.open(dialog); });
    int   actions{};
    auto& confirm = dialog.content().add<Button>(Length::fixed(1), "OK", [&] {
        ++actions;
        desk.close();
    });
    desk.open(outer);
    desk.update(Key::kToggle);
    Check(desk.focused() == &confirm && actions == 0, "opening key is not delivered twice");
    desk.update(Key::kTab);
    Check(desk.focused() == &confirm && !desk.focus(background), "modal owns focus");
    desk.update(mouse(PointerAction::kPress, 3, 0));
    desk.update(mouse(PointerAction::kRelease, 3, 0));
    Check(!background.checked() && desk.active() == &dialog, "outside clicks cannot leak through");
    desk.update(Key::kToggle);
    Check(actions == 1 && desk.focused() == &opener, "return focus to opener");
    desk.update(Key::kCancel);
    Check(desk.active() == nullptr && desk.focused() == &background, "return to desktop");
}

void move_and_resize() {
    Desktop desk(kScreen);
    auto&   pane = desk.window("Log", kPopup);
    desk.open(pane);
    const auto kStart = pane.bounds();
    desk.update(mouse(PointerAction::kPress, kStart.left + 1, kStart.top));
    desk.update(mouse(PointerAction::kMove, 2, 2));
    Check(pane.bounds().left == 1 && pane.bounds().top == 2, "anchor offset retained");
    desk.update(Key::kCancel);
    Check(pane.bounds() == kStart && desk.active() == &pane, "escape cancels drag, not window");
    desk.update(mouse(PointerAction::kPress, kStart.left, kStart.top));
    desk.update(mouse(PointerAction::kRelease, 0, 0));
    desk.update(mouse(PointerAction::kPress, kPopup.columns - 1, kPopup.rows - 1));
    desk.update(mouse(PointerAction::kRelease, 35, 11));
    Check(pane.bounds() == Rect{.width = 36, .height = 12}, "drag corner to resize");
    desk.update(Resize{.size = {.columns = 8, .rows = 2}});
    Check(pane.bounds().width == 8 && pane.bounds().height == 2, "fit small screen");
    desk.update(Resize{.size = kScreen});
    Check(pane.bounds().width == 36, "recover preferred width");
    desk.update(mouse(PointerAction::kPress, 33, 0));
    Check(desk.active() == nullptr, "close icon");
}

void inactive_layers() {
    Desktop     desk(kScreen);
    auto&       panel = desk.root().add<Box>(Length::fixed(1));
    const auto& item  = panel.add<CheckBox>(Length::flex(), "Item");
    desk.update(mouse(PointerAction::kPress, 1, 0));
    panel.enable(false);
    desk.update(mouse(PointerAction::kRelease, 1, 0));
    Check(!item.checked(), "disabled parent cancels a captured press");
    panel.enable(true);
    auto& tools   = desk.window("Tools", kPopup);
    auto& confirm = desk.window("Confirm", kPopup, WindowKind::kModal);
    desk.open(tools);
    desk.update(mouse(PointerAction::kPress, 1, 0));
    desk.update(mouse(PointerAction::kRelease, 1, 0));
    desk.open(confirm);
    desk.close();
    Check(desk.focused() == &item, "modal opened from root returns there over a visible panel");
    desk.open(tools);
    desk.update(Resize{.size = {.columns = 18, .rows = 10}});
    desk.update(mouse(PointerAction::kPress, 2, tools.bounds().top));
    desk.update(mouse(PointerAction::kMove, 2, 0));
    desk.update(Key::kCancel);
    desk.update(Resize{.size = kScreen});
    Check(tools.bounds().width == kPopup.columns && tools.bounds().top == 6,
          "escape restores preferred size and automatic centering");
}

void move_only_action() {
    Desktop desk(kScreen);
    int     result{};
    desk.root().add<Button>(Length::fixed(1), "Send",
                            [value = std::make_unique<int>(42), &result] { result = *value; });
    desk.update(mouse(PointerAction::kPress, 1, 0));
    desk.update(mouse(PointerAction::kRelease, 1, 2));
    Check(result == 0, "release outside cancels button");
    desk.update(TextInput{.text = " "});
    Check(result == 42, "move-only callback");
    Check(!desk.update(TextInput{.text = "q"}), "global shortcut");
}

}  // namespace

int main() {
    layout();
    nested_modal();
    move_and_resize();
    inactive_layers();
    move_only_action();
}

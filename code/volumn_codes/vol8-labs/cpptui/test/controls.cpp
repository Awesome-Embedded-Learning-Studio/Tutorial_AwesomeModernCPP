#include "cpptui/controls.hpp"

#include <array>
#include <string>
#include <vector>

#include "check.hpp"
#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/event.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/table.hpp"
#include "cpptui/text.hpp"

namespace {

using namespace cpptui;
using cpptui::test::Check;

Pointer at(PointerAction action, int column, int row) {
    return {.action = action, .position = {.column = column, .row = row}};
}

void table() {
    Desktop                   desk({.columns = 22, .rows = 5});
    const std::vector<Column> kColumns{{.title = "设备", .width = 6}, {.title = "地址"}};
    std::vector<Row>          rows;
    constexpr int             kRowCount = 12;
    rows.reserve(kRowCount);
    for (int i = 0; i < kRowCount; ++i) {
        rows.push_back({"设备编号", std::to_string(i)});
    }
    auto& view = desk.root().add<Table>(Length::flex(), kColumns, rows);
    Check(desk.frame().plain_text().contains("设备  0"), "clip without half a glyph");
    desk.update(Key::kEnd);
    Check(view.selected() == 11 && view.first_visible() == 8, "end scrolls the last row into view");
    desk.update(at(PointerAction::kScrollUp, 4, 2));
    Check(view.first_visible() == 7 && view.selected() == 11, "wheel does not change selection");
    desk.update(at(PointerAction::kPress, 3, 1));
    desk.update(at(PointerAction::kRelease, 3, 1));
    Check(view.selected() == 7, "hit testing includes header and scrolling");
    desk.update(Key::kHome);
    desk.update(at(PointerAction::kPress, 21, 1));
    desk.update(at(PointerAction::kMove, 21, 3));
    desk.update(at(PointerAction::kRelease, 18, 14));
    Check(view.first_visible() == 8, "drag thumb outside control");
    view.replace({});
    Check(view.selection() == nullptr && view.first_visible() == 0, "empty data");
    desk.update(Key::kEnd);
    view.replace({{"板卡", "0"}});
    Check(view.selected() == 0, "reload small dataset");
}

void choices() {
    Desktop                        desk({.columns = 11, .rows = 8});
    const auto&                    slider = desk.root().add<Slider>(Length::fixed(1), 100);
    const std::vector<std::string> kModes{"one", "two", "three"};
    const auto&                    group = desk.root().add<RadioGroup>(Length::fixed(3), kModes);
    const auto&                    list  = desk.root().add<ListView>(Length::flex(), kModes);
    desk.update(at(PointerAction::kPress, 5, 0));
    Check(slider.value() == 50, "slider midpoint");
    desk.update(at(PointerAction::kRelease, 40, 20));
    Check(slider.value() == 100, "slider clamps after capture");
    desk.update(at(PointerAction::kPress, 3, 0));
    desk.update(Key::kCancel);
    desk.update(at(PointerAction::kRelease, 1, 0));
    Check(slider.value() == 100, "escape restores the value before the drag");
    desk.update(Key::kTab);
    desk.update(Key::kLeft);
    Check(group.value() == "three", "radio wraps backwards");
    desk.update(Key::kTab);
    desk.update(Key::kDown);
    Check(list.value() == "two", "list without header");
    desk.update(Key::kTheme);
    Check(desk.theme().name == "PAPER", "F2 colour switch");
}

void clipping() {
    Canvas canvas({.columns = 8, .rows = 1});
    canvas.write({}, "abcdefgh", {});
    Painter child(canvas, {.left = 2, .width = 4, .height = 1});
    child.text(-1, 0, "中文汉", {});
    Check(canvas.plain_text() == "abc文fgh\n", "a clipped glyph cannot spill into a sibling");
    for (const int kWidth : std::array{0, 1, 2, 4, 8}) {
        Desktop desk({.columns = kWidth, .rows = 1});
        desk.root().add<ProgressBar>(Length::flex(), 100);
        const auto kText = desk.frame().plain_text();
        Check(TextWidth(kText) == kWidth + 1, "terminal row plus newline");
    }
}

}  // namespace

int main() {
    table();
    choices();
    clipping();
}

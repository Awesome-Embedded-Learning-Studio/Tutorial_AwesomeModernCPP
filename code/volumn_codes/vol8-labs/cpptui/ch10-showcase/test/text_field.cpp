#include "cpptui/text_field.hpp"

#include <array>
#include <string>

#include "check.hpp"
#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/event.hpp"
#include "cpptui/theme.hpp"

namespace {

using namespace cpptui;
using cpptui::test::Check;

Pointer at(PointerAction action, int column) {
    return {.action = action, .position = {.column = column, .row = 0}};
}

void focus_and_shortcuts() {
    Desktop     desk({.columns = 12, .rows = 2});
    const auto& first  = desk.root().add<TextField>(Length::fixed(1));
    const auto& second = desk.root().add<TextField>(Length::fixed(1));
    for (const auto* const kText : std::array{"q", "Q", "t", "T", " "}) {
        Check(desk.update(TextInput{.text = kText}), "typing q must not quit");
    }
    Check(first.text() == "qQtT " && desk.theme().name == kLagoon.name,
          "editor owns printable input");
    desk.update(Key::kTab);
    desk.update(TextInput{.text = "字"});
    Check(first.text() == "qQtT " && second.text() == "字", "only the focused field edits");
    const auto kFrame = desk.frame();
    Check(kFrame.at({.column = 5}).style.background != kLagoon.warm(), "old caret disappears");
    Check(kFrame.at({.column = 2, .row = 1}).style.background == kLagoon.warm(),
          "caret follows focus");
}

void code_points() {
    TextField field("AB");
    field.input(Key::kLeft);
    for (const auto* const kPart :
         std::array{"e", "\u0301", "👩", "🏽", "\u200D", "💻", "🇨", "🇳"}) {
        Check(field.input(TextInput{.text = kPart}), "handle individual code points");
    }
    Check(field.text() == "Ae\u0301👩🏽‍💻🇨🇳B",
          "cluster across events before existing suffix");
    field.input(Key::kBackspace);
    Check(field.text() == "Ae\u0301👩🏽‍💻B", "backspace a flag");
    field.input(Key::kLeft);
    field.input(Key::kDelete);
    Check(field.text() == "Ae\u0301B", "delete an entire joined emoji");
    field.input(Key::kHome);
    field.input(Key::kBackspace);
    field.input(Key::kRight);
    field.input(Key::kDelete);
    field.input(Key::kEnd);
    field.input(Key::kDelete);
    Check(field.text() == "AB", "combining marks move with the base letter");
}

void selection() {
    Desktop desk({.columns = 14, .rows = 1});
    desk.root().padding(2, 0);
    const auto& field = desk.root().add<TextField>(Length::flex(), "A汉e\u0301ZY");
    desk.update(at(PointerAction::kPress, 3));
    desk.update(at(PointerAction::kMove, 6));
    desk.update(at(PointerAction::kRelease, 6));
    const auto kFrame = desk.frame();
    Check(kFrame.at({.column = 4}).columns == 0 &&
              kFrame.at({.column = 5}).style.background == kLagoon.accent(),
          "highlight whole selected glyphs");
    desk.update(TextInput{.text = "X"});
    Check(field.text() == "AXZY", "replace a forward selection");
    desk.update(at(PointerAction::kPress, 5));
    desk.update(at(PointerAction::kRelease, 3));
    desk.update(Key::kBackspace);
    Check(field.text() == "AY", "delete a reverse selection");
    desk.update(at(PointerAction::kPress, 3));
    desk.update(at(PointerAction::kMove, 20));
    desk.update(Key::kCancel);
    desk.update(TextInput{.text = "中"});
    Check(field.text() == "A中Y", "cancel restores the anchor");
    desk.update(at(PointerAction::kPress, 4));
    desk.update(at(PointerAction::kRelease, 20));
    desk.update(Key::kDelete);
    Check(field.text() == "A中", "capture outside bounds from the second half of a wide glyph");
}

void scrolling() {
    Desktop     desk({.columns = 4, .rows = 1});
    const auto& field = desk.root().add<TextField>(Length::flex(), "a中b");
    Check(desk.frame().plain_text() == "中b \n", "scroll by a whole glyph to show the caret");
    desk.update(at(PointerAction::kPress, 0));
    desk.update(at(PointerAction::kRelease, 0));
    desk.update(TextInput{.text = "x"});
    Check(field.text() == "ax中b", "pointer hit includes horizontal scroll offset");
    desk.update(Key::kHome);
    desk.update(Resize{.size = {.columns = 3, .rows = 1}});
    Check(desk.frame().plain_text() == "ax \n", "clip before a wide glyph");
    desk.update(Key::kRight);
    desk.update(Key::kRight);
    Check(desk.frame().plain_text() == "x中\n", "keep a wide caret visible");
    desk.update(Resize{.size = {.columns = 1, .rows = 1}});
    Check(desk.frame().at({}).style.background == kLagoon.warm(), "one column still shows a caret");
    desk.update(Resize{.size = {.columns = 0, .rows = 1}});
    Check(desk.frame().plain_text() == "\n", "empty width");
    desk.update(Resize{.size = {.columns = 5, .rows = 1}});
    Check(desk.frame().plain_text() == "ax中b\n", "reveal the prefix after growing");
}

void unsafe_input() {
    TextField field("\x1B[31m\n");
    Check(field.text() == "\uFFFD[31m\uFFFD", "initial controls are inert");
    field.set_text("A\xC2\x9B\xFF!");
    field.input(Key::kLeft);
    field.input(TextInput{.text = "\r\t"});
    field.input(Key::kBackspace);
    Check(field.text() == "A\uFFFD\uFFFD\uFFFD!", "replacement bytes keep the caret aligned");
    Check(!field.input(Key::kCancel) && !field.input(Key::kToggle),
          "pass unrelated events through");
    field.enable(false);
    Check(!field.input(TextInput{.text = "a"}), "a disabled field does not edit");
}

}  // namespace

int main() {
    focus_and_shortcuts();
    code_points();
    selection();
    scrolling();
    unsafe_input();
}

#include "cpptui/canvas.hpp"

#include <string>

#include "check.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/icon.hpp"
#include "cpptui/renderer.hpp"

namespace {

using cpptui::Canvas;
using cpptui::test::Check;

void check_wide_glyphs() {
    constexpr cpptui::Size kLine{.columns = 4, .rows = 1};
    Canvas                 line(kLine);
    line.write({}, "时钟", {});
    Check(line.at({.column = 1}).columns == 0, "continuation cell");
    line.write({.column = 1}, "A", {});
    Check(line.plain_text() == " A钟\n", "overwrite right half");
    line.write({.column = 2}, "B", {});
    Check(line.plain_text() == " AB \n", "overwrite left half");
    line.write({}, "时钟", {});
    line.write({.column = 1}, "汉", {});
    Check(line.plain_text() == " 汉 \n", "overlap two wide glyphs");
    line.write({.column = 3}, "字", {});
    line.write({.column = -1}, "界X", {});
    Check(line.plain_text() == " X  \n", "clip both sides");
    line.write({}, "A中B", {}, 2);
    Check(line.plain_text() == "AX  \n", "budget stops before partial glyph");
    line.write({}, "时钟", {});
    line.clear_rows(0, 1, {});
    Check(line.plain_text() == "    \n" && line.at({.column = 1}).columns == 1,
          "clear continuation");
}

void check_deltas() {
    cpptui::Renderer renderer;
    Canvas           line({.columns = 4, .rows = 1});
    line.write({}, "中文", {});
    Check(renderer.render(line).contains("中文"), "initial repaint");
    Check(renderer.render(line).empty(), "unchanged frame");
    line.write({}, "A", {});
    const auto kDelta = renderer.render(line);
    Check(kDelta.contains("A ") && !kDelta.contains("文"), "only repaint changed columns");
    line.write({}, "A", {.foreground = 0xFFAABB});
    Check(renderer.render(line).contains("255;170;187"), "style change");
    Check(renderer.render(Canvas({.columns = 1, .rows = 1})).contains("\x1b[2J"), "resize");
    line.write({}, "\x1b[2J", {});
    Check(!line.plain_text().contains('\x1b'), "escape is not printable text");
}

void check_icon() {
    constexpr cpptui::Icon kMark({0b10100000, 0b01100000});
    Canvas                 line({.columns = 3, .rows = 1});
    kMark.draw(line, {}, {});
    Check(line.plain_text() == "▀▄█\n", "top, bottom and full pixel pairs");
}

}  // namespace

int main() {
    check_wide_glyphs();
    check_deltas();
    check_icon();
}

#include <iostream>

#include "cpptui/canvas.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/widget.hpp"

namespace {
using namespace cpptui;

class Notice final : public Widget {
public:
    Notice() : Widget(false) {}

private:
    void paint(Painter& painter, const Look& look) const override {
        painter.centered(0, "候车室", look.ink());
        painter.centered(1, "开往海边的列车（加班车）", look.ink());
    }
};
}  // namespace

int main() {
    cpptui::Canvas  canvas({.columns = 30, .rows = 4});
    cpptui::Painter board(canvas, {.width = 30, .height = 4});
    board.border({});
    board.text(15, 1, "│ 2 号站台", {});
    board.text(15, 2, "│ 09:30 发车", {});

    Notice notice;
    notice.arrange({.left = 1, .top = 1, .width = 14, .height = 2});
    notice.render(canvas, {.theme = cpptui::kLagoon});
    std::cout << canvas.plain_text();
}

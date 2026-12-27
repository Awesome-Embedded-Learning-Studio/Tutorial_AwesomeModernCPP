#include <format>
#include <iostream>
#include <string>
#include <utility>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/widget.hpp"

namespace {
using namespace cpptui;

class Pane final : public Widget {
public:
    explicit Pane(std::string title) : Widget(false), title_(std::move(title)) {}

private:
    void paint(Painter& painter, const Look& look) const override {
        painter.border(look.ink());
        painter.centered(1, std::format("{} {} 列", title_, painter.width()), look.ink());
    }

    std::string title_;
};
}  // namespace

int main() {
    using namespace cpptui;
    Canvas canvas({.columns = 50, .rows = 3});
    Box    row(Axis::kRow, 1);
    row.add<Pane>(Length::flex(1), "目录");
    row.add<Pane>(Length::flex(2), "正文");
    row.add<Pane>(Length::flex(1), "批注");
    row.arrange({.width = canvas.size().columns, .height = canvas.size().rows});
    row.render(canvas, {.theme = kLagoon});
    std::cout << canvas.plain_text();
}

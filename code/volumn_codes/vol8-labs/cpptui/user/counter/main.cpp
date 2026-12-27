#include <format>

#include "cpptui/app.hpp"
#include "cpptui/box.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/geometry.hpp"

namespace {
using namespace cpptui;

class Counter final : public Desktop {
public:
    explicit Counter(Size size) : Desktop(size) {
        root().padding(2, 1);
        root().title("第一块面板");
        auto& number = root().add<Label>(Length::flex(), "计数  0", Tone::kBanner);
        root().add<Label>(Length::fixed(1), "");
        auto& buttons = root().add<Box>(Length::fixed(3), Axis::kRow, 1);
        buttons.add<Button>(Length::flex(), "加一", [this, &number] {
            number.set_text(std::format("计数  {}", ++count_));
        });
        buttons.add<Button>(Length::flex(), "清零", [this, &number] {
            count_ = 0;
            number.set_text("计数  0");
        });
        root().add<Label>(Length::fixed(1), "");
        root().add<Label>(Length::fixed(1), "Tab 切换   Enter 按下   Q 退出", Tone::kQuiet);
    }

private:
    unsigned count_{};
};
}  // namespace

int main(int argc, char** argv) {
    return cpptui::Run<Counter>(argc, argv, {.columns = 46, .rows = 13});
}

#include "cpptui/app.hpp"
#include "cpptui/box.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/window.hpp"

namespace {
using namespace cpptui;

class Palette final : public Desktop {
public:
    explicit Palette(Size size) : Desktop(size) {
        set_theme(kPlum);
        auto& panel   = window("画布设置", {.columns = 44, .rows = 9});
        auto& confirm = window("恢复默认主题？", {.columns = 40, .rows = 7}, WindowKind::kModal);
        root().title("配色预览");
        root().padding(2, 1);
        auto& tools = root().add<Box>(Length::fixed(3), Axis::kRow, 2);
        tools.add<Button>(Length::flex(), "打开画布设置", [this, &panel] { open(panel); });
        tools.add<Button>(Length::flex(), "切换主题", [this] { cycle_theme(); });
        root().add<Label>(Length::flex(), "");
        root().add<Label>(Length::fixed(1), "Tab 切换  Enter 确认  Esc 关窗  q 退出", Tone::kQuiet);

        auto& body = panel.content();
        body.padding(2, 1);
        body.add<Label>(Length::fixed(1), "拖动标题栏移动，拖动右下角调整大小");
        body.add<Label>(Length::flex(), "拖动时按 Esc 还原", Tone::kWarm);
        body.add<Button>(Length::fixed(2), "恢复默认主题", [this, &confirm] { open(confirm); });

        confirm.content().padding(2, 0);
        confirm.content().add<Label>(Length::flex(), "试试点击窗外的“切换主题”");
        confirm.content().add<Button>(Length::fixed(2), "确认恢复", [this] {
            set_theme(kLagoon);
            close();
        });
        open(panel);
    }
};
}  // namespace

int main(int argc, char** argv) {
    return cpptui::Run<Palette>(argc, argv, {.columns = 66, .rows = 20});
}

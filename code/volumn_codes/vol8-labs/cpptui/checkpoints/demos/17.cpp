#include <format>

#include "cpptui/app.hpp"
#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/text_field.hpp"

namespace {
using namespace cpptui;

class StationSign {
public:
    explicit StationSign(Size size) : desktop_(size) {
        auto& form = desktop_.root();
        form.title("编辑站名");
        form.padding(3, 1);
        form.add<Label>(Length::fixed(3), "输入中文   左右键移动光标   拖动选字   Ctrl+C 退出",
                        Tone::kQuiet);
        refresh();
    }

    [[nodiscard]] Canvas frame() const { return desktop_.frame(); }

    bool update(const Event& event) {
        const bool kRunning = desktop_.update(event);
        refresh();
        return kRunning;
    }

private:
    void refresh() { sign_.set_text(std::format("下一站：{}", name_.text())); }

    Desktop    desktop_;
    TextField& name_ = desktop_.root().add<TextField>(Length::fixed(3), "海风路");
    Label&     sign_ = desktop_.root().add<Label>(Length::flex(), "", Tone::kBanner);
};
}  // namespace

int main(int argc, char** argv) {
    return cpptui::Run<StationSign>(argc, argv, {.columns = 64, .rows = 15});
}

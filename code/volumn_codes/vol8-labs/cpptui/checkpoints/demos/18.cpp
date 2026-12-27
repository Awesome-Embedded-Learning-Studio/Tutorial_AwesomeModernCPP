#include <format>
#include <utility>
#include <vector>

#include "cpptui/app.hpp"
#include "cpptui/box.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/table.hpp"

namespace {
using namespace cpptui;

class Timetable final : public Desktop {
public:
    explicit Timetable(Size size) : Desktop(size) {
        root().title("海风路站发车时刻表");
        root().padding(2, 1);
        std::vector<Column> columns{
            {.title = "车次", .width = 12},
            {.title = "发车时间", .width = 16},
            {.title = "终点站"},
            {.title = "站台", .width = 10},
        };
        std::vector<Row> rows;
        for (int i = 0; i < 36; ++i) {
            const auto kTime = std::format("{:02}:{:02}", 8 + (i / 4), (i % 4) * 15);
            rows.push_back({
                std::format("G{}", 101 + i),
                kTime,
                i % 2 == 0 ? "灯塔湾" : "青松岭",
                std::format("{} 号", 1 + (i % 4)),
            });
        }
        root().add<Table>(Length::flex(), std::move(columns), std::move(rows));
        root().add<Label>(Length::fixed(2), "上下键选车次   Home/End 到首末行   滚轮翻看   q 退出",
                          Tone::kQuiet);
    }
};
}  // namespace

int main(int argc, char** argv) {
    return cpptui::Run<Timetable>(argc, argv, {.columns = 66, .rows = 17});
}

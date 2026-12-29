#include "chart.hpp"

#include <string>

#include "check.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "telemetry.hpp"

int main() {
    using namespace cpptui;
    using namespace cpptui::demo;
    using cpptui::test::Check;
    constexpr Size   kSize{.columns = 60, .rows = 14};
    constexpr int    kSeconds = 1;
    constexpr double kOld     = 900.0;
    constexpr double kNow     = 200.0;
    constexpr double kPeak    = 400.0;
    Probe            current{.label = "电流", .unit = "mA", .scale = {.low = 0, .high = 1000}};
    current.samples.fill(kOld);
    current.push(kPeak);
    for (int i = 0; i < kSampleRate; ++i) {
        current.push(kNow);
    }
    Canvas      canvas(kSize);
    const Chart kChart{.probe = current, .seconds = kSeconds, .color = palette::kMint};
    kChart.draw(canvas, {.width = kSize.columns, .height = kSize.rows});
    const auto kText = canvas.plain_text();
    Check(kText.contains("峰值 400 mA"), "include the sample at -1s, exclude older 900 mA samples");
    Check(kText.contains("最低 200 mA"), "minimum in visible window");
    Check(kText.contains("均值 218 mA"), "mean of all eleven visible samples");
}

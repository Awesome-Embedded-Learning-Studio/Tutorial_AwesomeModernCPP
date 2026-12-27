#include <iostream>

#include "chart.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "telemetry.hpp"

int main() {
    using namespace cpptui;
    using namespace cpptui::demo;
    constexpr Size  kSize{.columns = 60, .rows = 14};
    Canvas          canvas(kSize);
    const Telemetry kTelemetry;
    const Chart     kChart{
        .probe   = kTelemetry.probes().front(),
        .seconds = kWindows.front(),
        .color   = palette::kMint,
    };
    kChart.draw(canvas, {.width = kSize.columns, .height = kSize.rows});
    std::cout << canvas.plain_text();
}

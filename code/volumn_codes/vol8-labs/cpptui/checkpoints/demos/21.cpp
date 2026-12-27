#include <array>
#include <iostream>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/plot.hpp"

int main() {
    using namespace cpptui;
    constexpr Size       kSize{.columns = 36, .rows = 5};
    Canvas               canvas(kSize);
    plot::Braille        chart(kSize);
    constexpr std::array kReadings{0.1, 0.7, 0.2, 0.9, 0.5, 0.6, 0.1};
    chart.trace(kReadings, {});
    chart.draw(canvas, {}, {});
    std::cout << "七个采样点\n" << canvas.plain_text();
}

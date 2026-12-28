#pragma once

#include <chrono>
#include <cstddef>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "telemetry.hpp"

namespace cpptui::demo {

class Monitor {
public:
    explicit Monitor(Size size);
    bool                                    update(const Event& event);
    [[nodiscard]] Canvas                    frame() const;
    [[nodiscard]] std::chrono::milliseconds interval() const;

private:
    bool handle(Key key);
    void select(Point point);
    void draw_header(Canvas& canvas, int rows) const;
    void draw_probe(Canvas& canvas, Rect area, std::size_t index) const;
    void draw_gauges(Canvas& canvas, int row) const;

    Size        size_;
    Telemetry   telemetry_;
    std::size_t selected_{};
    std::size_t window_{kWindows.size() / 2};
    bool        paused_{};
};

}  // namespace cpptui::demo

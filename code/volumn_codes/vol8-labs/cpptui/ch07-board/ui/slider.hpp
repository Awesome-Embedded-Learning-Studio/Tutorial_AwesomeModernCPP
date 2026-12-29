#pragma once
#include "buttons.hpp"

namespace tui {
struct Slider {
    int                value = 20;
    std::optional<int> start;

    bool input(const Event& e, Rect box) {
        if (start && (e.text == "\x1b" || e.kind == Event::resize)) {
            value = *start;
            start.reset();
            return true;
        }
        if (e.text == "\x1b[D" || e.text == "\x1b[C") {
            value = std::clamp(value + (e.text == "\x1b[D" ? -1 : 1), 0, 100);
            return true;
        }
        if (e.kind != Event::pointer || box.w < 2)
            return false;
        auto p = e.mouse;
        if (p.action == Pointer::down && box.contains(p.x, p.y))
            start = value;
        if (!start || p.action == Pointer::wheel_down || p.action == Pointer::wheel_up)
            return false;
        value = 100 * std::clamp(p.x - box.x, 0, box.w - 1) / (box.w - 1);
        if (p.action == Pointer::up)
            start.reset();
        return true;
    }
    void paint(Canvas& c, Rect box) const {
        if (box.w < 2)
            return;
        c.put(box.x, box.y, std::string(box.w, '-'));
        c.put(box.x + value * (box.w - 1) / 100, box.y, "#", 36);
    }
};
}  // namespace tui

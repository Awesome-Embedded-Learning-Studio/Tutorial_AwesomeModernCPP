#pragma once
#include "../click.hpp"

struct DragScope : ClickScope {
    std::optional<int> start;

    bool update(const tui::Event& e, tui::Size size) {
        if (e.kind == tui::Event::resize || e.text == "\x1b") {
            if (start)
                split = *start;
            start.reset();
            return true;
        }
        if (size.cols >= 27 && size.rows >= 14) {
            if (e.text == "\x1b[D" || e.text == "\x1b[C") {
                split = divider(size) + (e.text == "\x1b[D" ? -1 : 1);
                split = divider(size);
            }
            if (e.kind == tui::Event::pointer) {
                auto m = e.mouse;
                if (m.action == tui::Pointer::down && m.x == divider(size) && m.y >= 1 && m.y < 13)
                    start = split;
                if (start) {
                    split = std::clamp(m.x, 9, size.cols - 18);
                    if (m.action == tui::Pointer::up)
                        start.reset();
                    return true;
                }
            }
        }
        return ClickScope::update(e, size);
    }
};

#pragma once
#include "dialogs.hpp"

struct Windows : Dialogs {
    struct Drag {
        tui::Rect before;
        int       x, y;
        bool      resize;
    };
    std::optional<Drag> drag;

    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            window = {18, 5, 36, 8};
            drag.reset();
        }
        if (drag && e.text == "\x1b") {
            window = drag->before;
            drag.reset();
            return true;
        }
        if (layer == history && e.kind == Event::pointer && fits(s)) {
            auto p            = e.mouse;
            auto [x, y, w, h] = window;
            if (p.action == Pointer::down && window.contains(p.x, p.y)) {
                bool corner = p.x == x + w - 1 && p.y == y + h - 1;
                if (corner || p.y == y)
                    drag = Drag{window, p.x, p.y, corner};
            }
            if (drag) {
                auto b  = drag->before;
                int  dx = p.x - drag->x, dy = p.y - drag->y;
                if (drag->resize) {
                    window.w = std::clamp(b.w + dx, 24, s.cols - b.x);
                    window.h = std::clamp(b.h + dy, 6, s.rows - b.y);
                } else {
                    window.x = std::clamp(b.x + dx, 0, s.cols - b.w);
                    window.y = std::clamp(b.y + dy, 0, s.rows - b.h);
                }
                if (p.action == Pointer::up)
                    drag.reset();
                return true;
            }
        }
        return Dialogs::update(e, s);
    }
};

#pragma once
#include "flex_counter.hpp"
#include "ui/painter.hpp"

struct CenteredCounter : FlexCounter {
    tui::Canvas frame(tui::Size s) {
        auto c = FlexCounter::frame(s);
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, std::string(r.w, ' '));
            tui::Painter{c, r}.centered(0, "[ " + b->label + " ]", b->pressed ? 7 : 0);
        }
        return c;
    }
};

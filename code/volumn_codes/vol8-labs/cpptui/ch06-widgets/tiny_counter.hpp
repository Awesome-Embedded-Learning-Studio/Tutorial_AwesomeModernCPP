#pragma once
#include "click_counter.hpp"

struct TinyCounter : ClickCounter {
    std::size_t focus = 0;

    bool update(const tui::Event& e, tui::Size s) {
        auto n = row.children.size();
        if (e.text == "\t")
            focus = (focus + 1) % n;
        if (e.text == "\x1b[Z")
            focus = (focus + n - 1) % n;
        if (e.text == "\r")
            row.children[focus]->action();
        if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down) {
            for (std::size_t i = 0; i < n; ++i) {
                if (row.children[i]->box.contains(e.mouse.x, e.mouse.y))
                    focus = i;
            }
        }
        return ClickCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Counter::frame(s);
        auto r = row.children[focus]->box;
        c.put(r.x, r.y - 1, "▼", 36, r.w);
        c.put(1, 6, "Tab 选择   Enter 确认");
        return c;
    }
};

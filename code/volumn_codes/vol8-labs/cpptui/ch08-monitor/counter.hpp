#pragma once
#include "ui/buttons.hpp"

struct Counter {
    unsigned value = 0;
    tui::Row row;

    Counter() {
        row.add({1, 3, 10, 1}, "加一", [this] { ++value; });
        row.add({12, 3, 10, 1}, "清零", [this] { value = 0; });
    }
    Counter(const Counter&)                             = delete;
    Counter&                  operator=(const Counter&) = delete;
    std::chrono::milliseconds interval() const { return {}; }
    bool                      update(const tui::Event& e, tui::Size) {
        if (e.text == "a")
            row.children[0]->action();
        if (e.text == "z")
            row.children[1]->action();
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(1, 1, std::format("计数  {}", value));
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, "[ " + b->label + " ]", b->pressed ? 7 : 0, r.w);
        }
        c.put(1, 5, "a 加一   z 清零   Q 退出");
        return c;
    }
};

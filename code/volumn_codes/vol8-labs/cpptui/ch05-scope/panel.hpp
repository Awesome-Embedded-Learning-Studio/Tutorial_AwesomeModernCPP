#pragma once
#include "app/loop.hpp"

struct Panel {
    unsigned                  count = 0;
    std::chrono::milliseconds interval() const { return {}; }
    bool                      update(const tui::Event& e, tui::Size) {
        if (e.text == "\r")
            ++count;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size size) const {
        tui::Canvas c(size.cols, size.rows);
        c.put(0, 0, std::format("{}x{} Enter={} Q 退出", size.cols, size.rows, count));
        return c;
    }
};

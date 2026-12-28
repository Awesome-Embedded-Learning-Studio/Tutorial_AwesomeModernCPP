#pragma once
#include "monitor.hpp"

struct Responsive : Monitor {
    tui::Canvas frame(tui::Size s) const {
        if (s.cols >= 68 && s.rows >= 15)
            return Monitor::frame(s);
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 30 || s.rows < 8) {
            c.put(0, 0, "Q 退出  请放大到 30x8");
            return c;
        }
        auto data = probes[channel].recent(windows[window]);
        c.put(0, 0,
              std::format("{} {}  {}s  {}", labels[channel], data.back(), windows[window],
                          paused ? "暂停" : "模拟"));
        tui::Dots dots(c, 0, 1, s.cols, s.rows - 2);
        tui::line(dots, data, 100);
        c.put(0, s.rows - 1, "↑↓通道 ←→时窗 空格暂停 Q退出");
        return c;
    }
};

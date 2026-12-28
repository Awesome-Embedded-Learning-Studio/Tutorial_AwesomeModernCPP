#pragma once
#include "app/run.hpp"
#include "wave.hpp"

struct Scope {
    int                 focus = 0;
    std::array<bool, 4> enabled{true, true, true, true};
    int                 split = 17;
    std::array<int, 4>  colors{36, 33, 35, 34};

    std::chrono::milliseconds interval() const { return {}; }
    bool                      update(const tui::Event& e, tui::Size) {
        if (e.text == "\x1b[B")
            focus = (focus + 1) % 4;
        if (e.text == "\x1b[A")
            focus = (focus + 3) % 4;
        if (e.text == " ")
            enabled[focus] = !enabled[focus];
        return e.text != "q" && e.text != "Q";
    }

    int divider(tui::Size s) const { return std::clamp(split, 9, std::max(9, s.cols - 18)); }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 27 || s.rows < 14) {
            c.put(0, 0, "Q 退出  请放大到 27x14");
            return c;
        }
        int edge = divider(s);
        c.put(0, 0, status(std::count(enabled.begin(), enabled.end(), true), 4));
        for (int i = 0; i < 4; ++i) {
            int y = 1 + i * 3;
            c.put(0, y, i == focus ? ">" : " ");
            c.put(1, y, enabled[i] ? "[x]" : "[ ]");
            c.put(5, y, tui::names[i], colors[i], edge - 5);
            for (int r = 0; r < 3; ++r)
                c.put(edge, y + r, "│");
            if (enabled[i])
                tui::wave(c, edge + 2, y, i, colors[i]);
            else
                c.put(edge + 2, y, "通道已关闭");
        }
        c.put(0, 13, "↑↓ 选择  空格开关  Q 退出");
        return c;
    }
};

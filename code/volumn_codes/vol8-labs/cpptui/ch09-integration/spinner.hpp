#pragma once
#include "app/run.hpp"

struct Spinner {
    int                       phase = 0;
    int                       delay = 200;
    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(delay); }
    bool                      update(const tui::Event& e, tui::Size) {
        if (e.kind == tui::Event::tick)
            phase = (phase + 1) % 4;
        if (e.text == " ")
            delay = delay == 200 ? 600 : 200;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(0, 0, std::format("{} 等待采样  {} ms", "|/-\\"[phase], delay));
        c.put(0, 2, "空格换速度  Q 退出");
        return c;
    }
};

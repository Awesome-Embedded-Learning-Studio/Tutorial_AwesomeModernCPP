#pragma once
#include "board.hpp"

struct BoardStudy : TinyBoard {
    int  style = 0;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.text == "\x0c" && layer == none) {
            style = (style + 1) % 3;
            return true;
        }
        return TinyBoard::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (!fits(s) || layer != none)
            return c;
        c.put(2, 21, "Ctrl+L 换版式");
        if (style == 2)
            return c;
        auto vertical   = style == 0 ? "┃" : "│";
        auto horizontal = style == 0 ? "━" : "─";
        for (int y = 2; y <= 15; ++y)
            c.put(s.cols / 2 - 1, y, vertical);
        for (int x = 1; x < s.cols - 1; ++x) {
            c.put(x, 2, horizontal);
            c.put(x, 15, horizontal);
        }
        return c;
    }
};

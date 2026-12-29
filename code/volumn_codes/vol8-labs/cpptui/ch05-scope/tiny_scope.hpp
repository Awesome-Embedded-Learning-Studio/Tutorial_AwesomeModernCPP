#pragma once
#include "ui/splitter.hpp"

struct TinyScope : DragScope {
    int  theme = 0;
    bool update(const tui::Event& e, tui::Size size) {
        if (e.text == "T" || e.text == "t") {
            constexpr std::array<int, 4> styles[] = {
                {36, 33, 35, 34}, {92, 96, 93, 95}, {0, 0, 0, 0}};
            theme  = (theme + 1) % 3;
            colors = styles[theme];
            return true;
        }
        return DragScope::update(e, size);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Scope::frame(s);
        if (s.cols >= 46 && s.rows >= 14)
            c.put(27, 13, "←→ 调宽  T 换色");
        return c;
    }
};

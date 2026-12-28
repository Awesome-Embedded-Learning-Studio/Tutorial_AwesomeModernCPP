#pragma once
#include "board.hpp"
#include "plot/bars.hpp"

struct HistoryBoard : TinyBoard {
    std::vector<int> rates;
    int              chosen = 0;

    bool update(const tui::Event& e, tui::Size s) {
        bool was_busy = busy;
        bool keep     = TinyBoard::update(e, s);
        if (!was_busy && busy)
            chosen = rate.value + 1;
        if (was_busy && !busy) {
            rates.push_back(chosen);
            if (rates.size() > 16)
                rates.erase(rates.begin());
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (fits(s) && layer == none) {
            c.put(2, 20, "已应用的频率 1..101 Hz  " + tui::bars(rates, 1, 101));
        }
        return c;
    }
};

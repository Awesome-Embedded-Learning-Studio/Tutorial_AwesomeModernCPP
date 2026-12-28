#pragma once
#include "windows.hpp"

struct TinyBoard : Windows {
    int         percent = 0;
    std::string applying;
    bool        busy = false;

    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(busy ? 200 : 0); }
    bool                      update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::tick) {
            if (busy && (percent += 5) == 100) {
                saved = applying;
                busy  = false;
                if (focus == preview)
                    focus = records;
            }
            return true;
        }
        bool keep = Windows::update(e, s);
        if (busy && layer == confirm)
            layer = none;
        if (accepted && !busy) {
            applying = pending;
            busy     = true;
            percent  = 0;
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Dialogs::frame(s);
        if (fits(s) && layer == none) {
            int bars = percent / 5;
            c.put(2, 19,
                  std::format("[{}{}] {}%", std::string(bars, '#'), std::string(20 - bars, '-'),
                              percent));
        }
        return c;
    }
};

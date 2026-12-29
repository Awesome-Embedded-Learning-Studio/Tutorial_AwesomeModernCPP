#pragma once
#include "counter.hpp"
#include "ui/press.hpp"

struct ClickCounter : Counter {
    tui::Press press;

    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::pointer)
            press.send(row, e.mouse);
        if (e.kind == tui::Event::resize || e.text == "\x1b")
            press.cancel();
        return Counter::update(e, s);
    }
};

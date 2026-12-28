#pragma once
#include "tiny_counter.hpp"
#include "ui/layout.hpp"

struct FlexCounter : TinyCounter {
    FlexCounter() {
        row.add({}, "加十", [this] { value += 10; });
        std::swap(row.children[1], row.children[2]);
    }
    bool update(const tui::Event& e, tui::Size s) {
        tui::layout(row, s.cols);
        if (e.text == "z") {
            value = 0;
            return true;
        }
        return TinyCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) {
        tui::layout(row, s.cols);
        return TinyCounter::frame(s);
    }
};

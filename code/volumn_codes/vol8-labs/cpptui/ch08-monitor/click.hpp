#pragma once
#include "scope.hpp"

struct ClickScope : Scope {
    bool update(const tui::Event& e, tui::Size size) {
        const auto& m = e.mouse;
        if (e.kind == tui::Event::pointer && m.action == tui::Pointer::down && size.cols >= 27 &&
            size.rows >= 14 && m.x < divider(size) && m.y >= 1 && m.y < 13) {
            focus          = (m.y - 1) / 3;
            enabled[focus] = !enabled[focus];
            return true;
        }
        return Scope::update(e, size);
    }
};

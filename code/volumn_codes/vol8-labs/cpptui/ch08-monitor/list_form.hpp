#pragma once
#include "edit_form.hpp"

struct ListForm : EditForm {
    static constexpr int capacity = 3;
    int                  top      = 0;

    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        auto m = e.mouse;
        if (fits(s) && e.kind == Event::pointer && Rect{2, 8, 14, capacity}.contains(m.x, m.y)) {
            int step = (m.action == Pointer::wheel_down) - (m.action == Pointer::wheel_up);
            if (step != 0) {
                top = std::clamp(top + step, 0, int(chips.size()) - capacity);
                return true;
            }
            if (m.action == Pointer::down) {
                focus = device;
                chip  = top + m.y - 8;
                return true;
            }
        }
        bool keep = EditForm::update(e, s);
        if (focus == device && (e.text == "\x1b[A" || e.text == "\x1b[B")) {
            top = std::clamp(top, chip - capacity + 1, chip);
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = EditForm::frame(s);
        if (!fits(s))
            return c;
        for (int i = 0; i < capacity; ++i) {
            auto label = (chip == top + i ? "> " : "  ") + chips[top + i];
            c.put(2, 8 + i, label, focus == device && chip == top + i ? 7 : 0);
        }
        c.put(2, 12, "已选 " + chips[chip]);
        return c;
    }
};

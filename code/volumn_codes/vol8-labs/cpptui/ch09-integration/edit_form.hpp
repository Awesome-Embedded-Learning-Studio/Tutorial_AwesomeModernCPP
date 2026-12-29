#pragma once
#include "form.hpp"
#include "ui/editor.hpp"

struct EditForm : Form {
    tui::Editor editor;
    bool        update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::resize)
            editor.dragging = false;
        if (fits(s)) {
            if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down &&
                tui::Rect{2, 4, 28, 1}.contains(e.mouse.x, e.mouse.y))
                focus = project;
            if (focus == project && editor.input(name, e))
                return true;
        }
        return Form::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Form::frame(s);
        if (fits(s) && focus == project)
            editor.paint(c, name);
        return c;
    }
};

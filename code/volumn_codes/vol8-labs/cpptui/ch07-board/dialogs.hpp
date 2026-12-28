#pragma once
#include "list_form.hpp"

struct Dialogs : ListForm {
    enum Layer {
        none,
        confirm,
        history
    } layer = none;
    tui::Rect   window{18, 5, 36, 8};
    bool        accepted = false;
    std::string pending, saved = "暂无记录";

    std::string settings() const {
        return std::format("{} {} {}Hz {}{}", name, chips[chip], rate.value + 1,
                           uart ? "UART " : "", spi ? "SPI" : "");
    }
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            layer = none;
            return ListForm::update(e, s);
        }
        if (!fits(s))
            return ListForm::update(e, s);
        auto m     = e.mouse;
        bool press = e.kind == Event::pointer && m.action == Pointer::down;
        if (layer != none && e.text == "\x1b") {
            layer = none;
            return true;
        }
        if (layer == confirm) {
            if (e.text == "\r") {
                accepted = true;
                layer    = none;
            }
            return true;
        }
        if (layer == history && e.kind == Event::pointer) {
            if (window.contains(m.x, m.y))
                return true;
            if (press)
                layer = none;
        }
        if (press && Rect{2, 17, 6, 1}.contains(m.x, m.y))
            focus = preview;
        if (press && Rect{16, 17, 6, 1}.contains(m.x, m.y))
            focus = records;
        bool button = press && m.y == 17 && ((m.x >= 2 && m.x < 8) || (m.x >= 16 && m.x < 22));
        if ((button || e.text == "\r") && (focus == preview || focus == records)) {
            layer = focus == preview ? confirm : history;
            if (layer == confirm)
                pending = settings();
            return true;
        }
        return ListForm::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = ListForm::frame(s);
        if (!fits(s) || layer == none)
            return c;
        auto [x, y, w, h] = window;
        for (int i = 0; i < h; ++i)
            c.put(x, y + i, std::string(w, ' '));
        c.put(x, y, layer == confirm ? "确认配置" : "查看记录", 7);
        c.put(x + 1, y + 2, layer == confirm ? pending : saved, 0, w - 2);
        c.put(x + 1, y + h - 2, layer == confirm ? "Enter 应用  Esc 取消" : "Esc 关闭", 0, w - 2);
        c.put(x + w - 1, y + h - 1, "+");
        return c;
    }
};

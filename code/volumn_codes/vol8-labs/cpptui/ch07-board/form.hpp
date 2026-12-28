#pragma once
#include "ui/icon.hpp"
#include "ui/painter.hpp"
#include "ui/slider.hpp"

struct Form {
    std::string              name = "温度记录仪";
    std::vector<std::string> chips{"F103C8", "F103RB", "F407VE", "F407ZG", "F411CE"};
    int                      chip = 0;
    bool                     uart = true, spi = false;
    tui::Slider              rate;
    enum Field {
        project,
        device,
        serial,
        bus,
        frequency,
        preview,
        records
    };
    int              focus = device;
    static bool      fits(tui::Size s) { return s.cols >= 68 && s.rows >= 24; }
    static tui::Rect right(tui::Size s) { return {s.cols / 2, 3, s.cols - s.cols / 2 - 2, 13}; }
    static tui::Rect track(tui::Size s) {
        auto r = right(s);
        return {r.x + 2, r.y + 10, r.w - 4, 1};
    }
    std::chrono::milliseconds interval() const { return {}; }
    bool                      update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        if (e.text == "q" || e.text == "Q")
            return false;
        if (e.kind == Event::resize)
            rate.input(e, track(s));
        if (!fits(s))
            return true;
        if (e.text == "\t")
            focus = (focus + 1) % 7;
        if (e.text == "\x1b[Z")
            focus = (focus + 6) % 7;
        if (e.kind == Event::pointer && e.mouse.action == Pointer::down &&
            track(s).contains(e.mouse.x, e.mouse.y))
            focus = frequency;
        if (rate.start || focus == frequency)
            rate.input(e, track(s));
        if (focus == device && e.text == "\x1b[B")
            chip = (chip + 1) % int(chips.size());
        if (focus == device && e.text == "\x1b[A")
            chip = (chip + int(chips.size()) - 1) % int(chips.size());
        if (focus == serial && e.text == " ")
            uart = !uart;
        if (focus == bus && e.text == " ")
            spi = !spi;
        return true;
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (!fits(s)) {
            c.put(0, 0, "Q 退出  请放大到 68x24");
            return c;
        }
        auto r = right(s);
        tui::Painter{c, {0, 0, s.cols, 1}}.centered(0, "TinyBoard  模拟配置", 7);
        c.put(2, 3, "工程名");
        c.put(2, 4, name, focus == project ? 7 : 0, 28);
        c.put(2, 7, "目标芯片");
        c.put(2, 8, chips[chip], focus == device ? 7 : 0);
        tui::icon(c, r.x + 2, r.y, 36);
        c.put(r.x + 2, 8, uart ? "[x] USART" : "[ ] USART", focus == serial ? 7 : 0);
        c.put(r.x + 2, 9, spi ? "[x] SPI" : "[ ] SPI", focus == bus ? 7 : 0);
        c.put(r.x + 2, 12, std::format("采样频率  {} Hz", rate.value + 1),
              focus == frequency ? 7 : 0);
        rate.paint(c, track(s));
        c.put(2, 17, "[预览]", focus == preview ? 7 : 0);
        c.put(16, 17, "[记录]", focus == records ? 7 : 0);
        c.put(2, 22, "Tab 切换   空格勾选   方向键调整   Q 退出");
        return c;
    }
};

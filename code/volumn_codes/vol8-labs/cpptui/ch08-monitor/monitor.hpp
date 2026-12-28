#pragma once
#include <array>
#include <numeric>

#include "app/run.hpp"
#include "plot/bars.hpp"
#include "plot/line.hpp"
#include "probe.hpp"

struct Monitor {
    std::array<Probe, 4>         probes;
    static constexpr int         windows[] = {4, 8, 12, 24};
    static constexpr const char* labels[]  = {"电流 mA", "电压 mV", "功率 mW", "温度 C"};
    int                          channel = 0, window = 2;
    bool                         paused = false;

    Monitor() {
        for (int i = 0; i < 241; ++i)
            sample();
    }
    void sample() {
        for (int i = 0; i < 4; ++i) {
            auto& p = probes[i];
            p.push(45 + int(34 * std::sin(p.sample * (0.11 + 0.03 * i))));
        }
    }
    std::chrono::milliseconds interval() const {
        return std::chrono::milliseconds(paused ? 0 : 100);
    }
    bool update(const tui::Event& e, tui::Size) {
        if (!paused && e.kind == tui::Event::tick)
            sample();
        if (e.text == " ")
            paused = !paused;
        if (e.text == "\x1b[B")
            channel = (channel + 1) % 4;
        if (e.text == "\x1b[A")
            channel = (channel + 3) % 4;
        if (e.text == "\x1b[C")
            window = (window + 1) % 4;
        if (e.text == "\x1b[D")
            window = (window + 3) % 4;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 68 || s.rows < 15) {
            c.put(0, 0, "Q 退出  请放大到 68x15");
            return c;
        }
        auto& p      = probes[channel];
        auto  values = p.recent(windows[window]);
        c.put(1, 0,
              std::format("{} {}   {}s   #{}  {}", labels[channel], values.back(), windows[window],
                          p.sample, paused ? "暂停" : "模拟采样"));
        tui::Dots dots(c, 1, 2, s.cols - 24, s.rows - 5);
        tui::line(dots, values, 100);
        double sum = std::accumulate(values.begin(), values.end(), 0.0);
        c.put(1, s.rows - 3,
              std::format("均值 {:.1f}  峰值 {}", sum / values.size(), std::ranges::max(values)));
        for (int i = 0; i < 4; ++i) {
            auto data = probes[i].recent(windows[window]);
            int  thin[18];
            for (int j = 0; j < 18; ++j)
                thin[j] = data[j * (data.size() - 1) / 17];
            c.put(s.cols - 21, i * 3 + 1, labels[i], i == channel ? 7 : 0);
            c.put(s.cols - 21, i * 3 + 2, tui::bars(thin, 0, 100));
        }
        c.put(1, s.rows - 1, "↑↓ 通道   ←→ 时间窗   空格暂停或继续   Q 退出");
        return c;
    }
};

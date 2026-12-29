#include "ui/slider.hpp"

struct Demo {
    tui::Slider               slider;
    tui::Rect                 box{1, 2, 21, 1};
    std::chrono::milliseconds interval() const { return {}; }
    bool                      update(const tui::Event& e, tui::Size) {
        slider.input(e, box);
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size size) const {
        tui::Canvas c(size.cols, size.rows);
        slider.paint(c, box);
        c.put(1, 0, std::format("{}%  Esc 撤销  Q 退出", slider.value));
        return c;
    }
};

int main(int argc, char** argv) {
    Demo demo;
    return tui::run(demo, argc, argv);
}

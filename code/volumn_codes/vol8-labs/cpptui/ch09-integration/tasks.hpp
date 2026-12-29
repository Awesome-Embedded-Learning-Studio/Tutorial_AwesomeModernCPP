#pragma once
#include <array>

#include "app/run.hpp"

struct Task {
    std::string_view label;
    int              percent;
};

inline constexpr std::array<Task, 3> tasks{{{"编译", 100}, {"链接", 60}, {"测试", 0}}};

template <class Viewer>
int check_viewer(Viewer& view) {
    tui::Size normal{68, 24};
    if (!view.frame(normal).plain().contains("> 编译"))
        return 1;
    if (!view.update({tui::Event::key, "\x1b[B"}, normal))
        return 2;
    if (!view.frame(normal).plain().contains("> 链接"))
        return 3;
    tui::Size small{30, 8};
    view.update({tui::Event::resize}, small);
    auto text = view.frame(small).plain();
    if (!text.contains("> 链接") || !text.contains("60%"))
        return 4;
    if (view.update({tui::Event::key, "Q"}, small))
        return 5;
    return 0;
}

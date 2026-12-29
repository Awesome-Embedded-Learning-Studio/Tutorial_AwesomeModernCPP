// Compare two releases at the very same coordinate, without a mouse or a terminal.
// From ch06-widgets: g++ -std=c++23 -I. examples/gesture.cpp -o /tmp/tui-gesture
// Run /tmp/tui-gesture. The first two rows must have different clear counts.
#include <iostream>

#include "flex_counter.hpp"

int main() {
    using tui::Event;
    using tui::Pointer;
    constexpr tui::Size size{52, 8};
    ClickCounter        counter;
    unsigned            clears   = 0;
    auto&               clear    = counter.row.children[1]->action;
    auto                original = clear;
    clear                        = [&] {
        ++clears;
        original();
    };
    auto send = [&](Pointer::Action action, int x) {
        counter.update(Event{Event::pointer, {}, {action, x, 3}}, size);
    };
    auto try_click = [&](unsigned initial, int down, int up, unsigned expected, unsigned calls) {
        counter.value = initial;
        clears        = 0;
        send(Pointer::down, down);
        send(Pointer::move, 12);
        send(Pointer::up, up);
        std::cout << initial << " -> " << counter.value << "  clear calls: " << clears << '\n';
        return counter.value == expected && clears == calls && !counter.row.children[0]->pressed &&
               !counter.row.children[1]->pressed;
    };
    if (!try_click(0, 1, 12, 0, 0) || !try_click(0, 12, 12, 0, 1) || !try_click(7, 1, 12, 7, 0) ||
        !try_click(7, 1, 1, 8, 0))
        return 1;
    for (auto kind : {Event::key, Event::resize}) {
        send(Pointer::down, 1);
        counter.update(Event{kind, kind == Event::key ? "\x1b" : ""}, size);
        send(Pointer::up, 1);
        if (counter.value != 8 || counter.row.children[0]->pressed)
            return 2;
    }

    FlexCounter flex;
    for (int cols : {52, 53, 54}) {
        flex.frame({cols, 8});
        int end = 1;
        std::cout << cols << " cols:";
        for (auto& child : flex.row.children) {
            const auto& r = child->box;
            if (r.x != end || !r.contains(r.x, r.y) || r.contains(r.x + r.w, r.y))
                return 3;
            end += r.w + 1;
            std::cout << ' ' << r.w;
        }
        std::cout << '\n';
        if (end != cols)
            return 4;
    }
}

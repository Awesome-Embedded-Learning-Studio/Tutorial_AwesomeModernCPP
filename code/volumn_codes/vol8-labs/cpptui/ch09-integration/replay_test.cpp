#include "board.hpp"
#include "centered_counter.hpp"
#include "responsive.hpp"
#include "tiny_scope.hpp"

int main() {
    using tui::Event;
    tui::Size size{88, 26};
    TinyScope scope;
    for (auto key : {"\x1b[B", " ", "\x1b[A"})
        scope.update({Event::key, key}, size);
    auto screen = scope.frame(size).plain();
    if (!screen.contains("通道  3/4") || !screen.contains("[ ] MOSI"))
        return 1;

    CenteredCounter counter;
    counter.update({Event::key, "\r"}, size);
    if (!counter.frame(size).plain().contains("计数  1"))
        return 2;
    counter.update({Event::key, "\x1b[Z"}, size);
    counter.update({Event::key, "\r"}, size);
    if (counter.value != 0)
        return 3;

    TinyBoard board;
    board.focus = Form::preview;
    board.update({Event::key, "\r"}, size);
    auto snapshot = board.pending;
    board.update({Event::key, "\r"}, size);
    board.focus = Form::project;
    board.update({Event::key, "\x01"}, size);
    board.update({Event::key, "A"}, size);
    for (int i = 0; i < 20; ++i)
        board.update({Event::tick}, size);
    if (board.saved != snapshot || board.focus != Form::project)
        return 4;
    if (!board.update({Event::key, "q"}, size) || board.name != "Aq")
        return 5;

    Responsive monitor;
    monitor.update({Event::key, " "}, size);
    auto samples = monitor.probes[0].sample;
    monitor.update({Event::tick}, size);
    monitor.update({Event::key, "\x1b[C"}, size);
    if (monitor.probes[0].sample != samples || monitor.interval().count() != 0)
        return 6;
    if (!monitor.frame({30, 8}).plain().contains("24s"))
        return 7;
    std::cout << "scope, counter, board, monitor ok\n";
}

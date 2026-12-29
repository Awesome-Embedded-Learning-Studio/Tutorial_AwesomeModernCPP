#include "history_board.hpp"

int main() {
    HistoryBoard board;
    tui::Size    size{68, 24};
    for (int v : {0, 50, 100}) {
        board.rate.value = v;
        board.focus      = Form::preview;
        board.update({tui::Event::key, "\r"}, size);
        board.update({tui::Event::key, "\r"}, size);
        board.rate.value = 9;
        for (int i = 0; i < 20; ++i)
            board.update({tui::Event::tick}, size);
    }
    auto text = board.frame(size).plain();
    std::cout << tui::bars(board.rates, 1, 101) << '\n';
    return text.contains("▁▄█") ? 0 : 1;
}

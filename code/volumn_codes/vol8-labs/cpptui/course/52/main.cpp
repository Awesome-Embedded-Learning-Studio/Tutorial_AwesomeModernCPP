#include "history_board.hpp"

int main(int argc, char** argv) {
    HistoryBoard board;
    return tui::run(board, argc, argv);
}

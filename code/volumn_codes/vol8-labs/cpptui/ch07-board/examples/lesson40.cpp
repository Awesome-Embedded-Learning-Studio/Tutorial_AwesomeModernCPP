#include "board.hpp"

int main(int argc, char** argv) {
    TinyBoard board;
    return tui::run(board, argc, argv);
}

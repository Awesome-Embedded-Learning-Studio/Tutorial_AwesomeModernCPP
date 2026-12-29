#include "tiny_counter.hpp"

int main(int argc, char** argv) {
    TinyCounter counter;
    return tui::run(counter, argc, argv);
}

#include "counter.hpp"

int main(int argc, char** argv) {
    Counter counter;
    return tui::run(counter, argc, argv);
}

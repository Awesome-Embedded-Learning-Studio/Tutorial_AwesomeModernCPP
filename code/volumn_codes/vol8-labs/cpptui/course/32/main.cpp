#include "centered_counter.hpp"

int main(int argc, char** argv) {
    CenteredCounter counter;
    return tui::run(counter, argc, argv);
}

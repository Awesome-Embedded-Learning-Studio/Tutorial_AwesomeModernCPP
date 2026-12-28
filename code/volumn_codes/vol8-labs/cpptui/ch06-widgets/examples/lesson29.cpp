#include "click_counter.hpp"

int main(int argc, char** argv) {
    ClickCounter counter;
    return tui::run(counter, argc, argv);
}

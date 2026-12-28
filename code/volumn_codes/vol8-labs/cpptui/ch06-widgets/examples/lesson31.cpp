#include "flex_counter.hpp"

int main(int argc, char** argv) {
    FlexCounter counter;
    return tui::run(counter, argc, argv);
}

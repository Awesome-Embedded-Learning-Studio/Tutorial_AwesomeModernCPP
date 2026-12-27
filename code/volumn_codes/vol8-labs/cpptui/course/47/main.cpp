#include "monitor.hpp"

int main(int argc, char** argv) {
    Monitor monitor;
    return tui::run(monitor, argc, argv);
}

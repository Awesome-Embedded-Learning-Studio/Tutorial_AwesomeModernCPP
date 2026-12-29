#include "responsive.hpp"

int main(int argc, char** argv) {
    Responsive monitor;
    return tui::run(monitor, argc, argv);
}

#include "app/run.hpp"
#include "panel.hpp"

int main(int argc, char** argv) {
    Panel panel;
    return tui::run(panel, argc, argv);
}

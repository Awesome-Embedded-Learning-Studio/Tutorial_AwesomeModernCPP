#include "spinner.hpp"

int main(int argc, char** argv) {
    Spinner spinner;
    return tui::run(spinner, argc, argv);
}

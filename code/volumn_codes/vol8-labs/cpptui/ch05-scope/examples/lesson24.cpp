#include "click.hpp"

int main(int argc, char** argv) {
    ClickScope scope;
    return tui::run(scope, argc, argv);
}

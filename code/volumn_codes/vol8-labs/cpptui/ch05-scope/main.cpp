#include "tiny_scope.hpp"

int main(int argc, char** argv) {
    TinyScope scope;
    return tui::run(scope, argc, argv);
}

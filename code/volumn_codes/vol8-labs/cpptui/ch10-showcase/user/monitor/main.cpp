#include "cpptui/app.hpp"
#include "monitor.hpp"

int main(int argc, char** argv) {
    return cpptui::Run<cpptui::demo::Monitor>(argc, argv);
}

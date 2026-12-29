#include "cpptui/app.hpp"
#include "cpptui/geometry.hpp"
#include "scope.hpp"

int main(int argc, char** argv) {
    constexpr cpptui::Size kPreview{.columns = 88, .rows = 24};
    return cpptui::Run<cpptui::demo::Scope>(argc, argv, kPreview);
}

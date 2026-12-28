#include <stdexcept>
#include <utility>

#include "terminal/session.hpp"

int main(int argc, char**) try {
    auto opened = tui::Session::open();
    if (!opened) {
        std::cerr << opened.error() << '\n';
        return 1;
    }
    auto owner = std::move(*opened);
    if (argc > 1)
        throw std::runtime_error("模拟中途退出");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 2;
}

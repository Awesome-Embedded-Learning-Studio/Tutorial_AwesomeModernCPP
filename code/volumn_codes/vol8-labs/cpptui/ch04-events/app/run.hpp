#pragma once
#include <charconv>

#include "loop.hpp"

namespace tui {
inline bool dimension(std::string_view s, int& value) {
    auto last       = s.data() + s.size();
    auto [p, error] = std::from_chars(s.data(), last, value);
    return error == std::errc{} && p == last && value > 0 && value <= 512;
}

template <class View>
int run(View& view, int argc, char** argv) {
    if (argc == 1)
        return interact(view);
    std::string_view mode = argv[1];
    Size             size{88, 26};
    if ((mode != "--plain" && mode != "--ansi") || (argc != 2 && argc != 4) ||
        (argc == 4 && (!dimension(argv[2], size.cols) || !dimension(argv[3], size.rows)))) {
        std::cerr << "usage: tui [--plain | --ansi] [columns rows]\n";
        return 2;
    }
    auto c = view.frame(size);
    std::cout << (mode == "--plain" ? c.plain() : Renderer{}.draw(std::move(c)));
    return std::cout ? 0 : 1;
}
}  // namespace tui

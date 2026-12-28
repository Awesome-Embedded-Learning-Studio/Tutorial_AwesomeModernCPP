#include <format>

#include "terminal/decoder.hpp"
#include "terminal/pointer.hpp"
#include "terminal/session.hpp"

int main(int argc, char**) {
    if (argc == 1) {
        for (auto s : {"\x1b[<0;1;1M", "\x1b[<0;88;26M"}) {
            auto p = tui::pointer(s);
            if (!p)
                return 1;
            std::cout << p->x << ',' << p->y << '\n';
        }
        return 0;
    }
    auto session = tui::Session::open();
    if (!session)
        return 1;
    tui::MouseMode mouse;
    tui::Decoder   decoder;
    char           byte;
    while (read(0, &byte, 1) == 1) {
        decoder.push({&byte, 1});
        auto input = decoder.pop();
        if (!input)
            continue;
        if (*input == "q" || *input == "\x03")
            break;
        if (auto p = tui::pointer(*input)) {
            std::cout << std::format("\x1b[{};{}H\x1b[7m+\x1b[0m", p->y + 1, p->x + 1)
                      << std::flush;
        }
    }
}

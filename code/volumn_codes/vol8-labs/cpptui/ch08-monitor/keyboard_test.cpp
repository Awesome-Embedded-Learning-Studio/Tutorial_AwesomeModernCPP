#include "tiny_scope.hpp"

int main() {
    TinyScope scope;
    tui::Size size{48, 14};
    for (auto key : {"\x1b[B", " ", "\x1b[A", "\x1b[D", "T", "T"}) {
        scope.update({tui::Event::key, key}, size);
    }
    auto c = scope.frame(size);
    std::cout << c.plain();
    if (scope.focus != 0 || scope.enabled[1] || scope.split != 16)
        return 1;
    if (!c.plain().contains("通道  3/4") || !c.plain().contains("[ ] MOSI"))
        return 1;
    return c.at(0, 1).text == ">" && c.at(5, 1).ink == 0 ? 0 : 1;
}

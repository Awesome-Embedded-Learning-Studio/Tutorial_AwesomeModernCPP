#include <iostream>

#include "terminal/decoder.hpp"

int main() {
    tui::Decoder input;
    for (auto part : {"\xe4", "\xb8", "\xad"}) {
        input.push(part);
        std::cout << input.pop().value_or("等待") << '\n';
    }
    input.push("\x1b[");
    if (input.pop())
        return 1;
    input.push("A\x1b");
    if (input.pop() != "\x1b[A" || input.pop() || input.pop(true) != "\x1b")
        return 1;
    std::cout << "Up, Esc\n";
}

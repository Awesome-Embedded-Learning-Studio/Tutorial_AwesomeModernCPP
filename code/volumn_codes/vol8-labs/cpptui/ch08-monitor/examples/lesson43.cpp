#include <iostream>

#include "probe.hpp"

int main() {
    Probe p;
    for (int tick = 0; tick <= 10; ++tick)
        p.push(tick * 100);
    auto window = p.recent(1);
    std::cout << "samples=" << window.size() << '\n';
    for (int ms : window)
        std::cout << ms << " ms\n";
}

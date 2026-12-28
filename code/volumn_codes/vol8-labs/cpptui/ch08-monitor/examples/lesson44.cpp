#include <iostream>
#include <numeric>

#include "plot/bars.hpp"
#include "probe.hpp"

int main() {
    Probe p;
    p.push(900);
    for (int i = 0; i <= 10; ++i)
        p.push(i == 5 ? 400 : 200);
    auto window = p.recent(1);
    std::cout << "  0..1000 mA  " << tui::bars(window, 0, 1000) << '\n';
    std::cout << "200..400  mA  " << tui::bars(window, 200, 400) << '\n';
    std::cout << "mean=" << std::accumulate(window.begin(), window.end(), 0.0) / window.size()
              << " peak=" << std::ranges::max(window) << " mA\n";
}

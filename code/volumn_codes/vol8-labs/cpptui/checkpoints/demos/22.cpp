#include <iomanip>
#include <iostream>

#include "telemetry.hpp"

int main() {
    using namespace cpptui::demo;
    Telemetry   telemetry;
    const auto& current = telemetry.probes().front();
    const auto  kBefore = current.samples.back();
    telemetry.advance();
    const auto kWindow = current.recent(1);
    std::cout << "最近 1 秒  " << kWindow.size() << " 个样本\n";
    std::cout << std::fixed << std::setprecision(0) << current.label << "  " << kBefore << " → "
              << current.samples.back() << ' ' << current.unit << '\n';
}

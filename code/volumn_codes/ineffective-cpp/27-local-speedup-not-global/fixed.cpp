// Ineffective C++ 27：在同一次请求里测计算和等待，再对照 Amdahl 估算。
// GCC 16.2.1: g++ -std=c++17 -O2 -Wall -Wextra -pthread fixed.cpp -o /tmp/request27
// 运行 /tmp/request27，模型假定其他耗时不变，实测的等待时间可能不同。
// https://www.cs.cornell.edu/courses/cs3410/2024fa/notes/parallel-perf.html

#include "request.hpp"

int main() {
    const auto [slow, fast] = compare(std::chrono::microseconds{400});
    const double p = slow.compute_us / slow.total_us;
    const double s = slow.compute_us / fast.compute_us;
    const double predicted = 1.0 / ((1.0 - p) + p / s);
    const double measured = slow.total_us / fast.total_us;

    std::printf("slow: compute %.2f us, wait %.2f us, total %.2f us\n", slow.compute_us,
                slow.total_us - slow.compute_us, slow.total_us);
    std::printf("fast: compute %.2f us, wait %.2f us, total %.2f us\n", fast.compute_us,
                fast.total_us - fast.compute_us, fast.total_us);
    std::printf("compute share %.2f%%, compute speedup %.3fx\n", 100 * p, s);
    std::printf("request: model %.3fx, measured %.3fx, time saved %.2f%%\n", predicted, measured,
                100 * (1 - fast.total_us / slow.total_us));
}

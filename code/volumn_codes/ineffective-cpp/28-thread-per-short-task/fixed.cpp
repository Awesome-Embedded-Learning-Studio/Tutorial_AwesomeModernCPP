// Ineffective C++ 28：比较直接求和与分四段求和，四个线程只处理这一批。

#include <array>
#include <numeric>
#include <thread>

#include "workload.hpp"

constexpr std::size_t kWorkers = 4;

long long direct(const Input& input) {
    return sum_squares(input, 0, input.size());
}

long long four_blocks(const Input& input) {
    std::array<long long, kWorkers> partial{};
    std::array<std::thread, kWorkers> workers;
    try {
        for (std::size_t t = 0; t < kWorkers; ++t) {
            workers[t] = std::thread([&input, &partial, t] {
                const auto first = input.size() * t / kWorkers;
                const auto last = input.size() * (t + 1) / kWorkers;
                partial[t] = sum_squares(input, first, last);
            });
        }
    } catch (...) {
        // 如果中途创建失败，先等已经启动的线程用完 partial。
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        throw;
    }
    for (auto& worker : workers) {
        worker.join();
    }
    return std::accumulate(partial.begin(), partial.end(), 0LL);
}

int main() {
    const auto input = make_input();
    const bool direct_ok = measure("direct", 0, input, direct);
    const bool blocks_ok = measure("four blocks", kWorkers, input, four_blocks);
    return direct_ok && blocks_ok ? 0 : 1;
}

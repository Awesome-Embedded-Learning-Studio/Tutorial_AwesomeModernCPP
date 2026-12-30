#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <numeric>

constexpr std::size_t kTasks = 10'000;
using Input = std::array<int, kTasks>;

inline Input make_input() {
    Input input;
    std::iota(input.begin(), input.end(), 0);
    return input;
}

inline long long sum_squares(const Input& input, std::size_t first, std::size_t last) {
    long long sum = 0;
    for (std::size_t i = first; i < last; ++i) {
        const long long x = input[i];
        sum += x * x;
    }
    return sum;
}

inline bool measure(const char* name, std::size_t created, const Input& input,
                    long long (*run)(const Input&)) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const long long sum = run(input);
    const auto stop = Clock::now();

    // 用平方和公式单独验算，避免几个版本算错了同一处还互相吻合。
    constexpr long long n = kTasks;
    constexpr long long expected = (n - 1) * n * (2 * n - 1) / 6;
    const std::chrono::duration<double, std::micro> elapsed = stop - start;
    std::printf("%s: tasks=%zu created=%zu sum=%lld time=%.3f us\n", name, input.size(), created,
                sum, elapsed.count());
    if (sum != expected) {
        std::fprintf(stderr, "%s: expected %lld\n", name, expected);
        return false;
    }
    return true;
}

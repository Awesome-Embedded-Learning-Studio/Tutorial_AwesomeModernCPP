#pragma once

#include <chrono>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ratio>
#include <thread>
#include <utility>

using U64 = std::uint64_t;

// 本实验 0 <= n <= 400099，平方和、校验公式的中间乘积和整批校验和都能放进 U64。
inline U64 compute_slow(U64 n) {
    U64 sum = 0;
    for (U64 i = 0; i < n; ++i) {
        sum += i * i;
    }
    return sum;
}

inline U64 compute_fast(U64 n) {
    U64 products = 0;
    U64 i = 0;
    for (; i + 1 < n; i += 2) {
        products += i * (i + 1);
    }
    // 每对平方和是 2 * i * (i + 1) + 1，乘二和加一可以留到循环外一起算。
    U64 sum = 2 * products + n / 2;
    if (i < n) {
        sum += i * i;
    }
    return sum;
}

inline U64 expected(U64 n) {
    return n == 0 ? 0 : (n - 1) * n * (2 * n - 1) / 6;
}

struct Timing {
    double compute_us = 0;
    double total_us = 0;
    U64 checksum = 0;
};

inline void measure(Timing& times, U64 (*compute)(U64), U64 n, std::chrono::microseconds wait) {
    using Clock = std::chrono::steady_clock;
    using Microseconds = std::chrono::duration<double, std::micro>;

    const auto start = Clock::now();
    const U64 result = compute(n);
    const auto done = Clock::now();
    if (wait.count() > 0) {
        std::this_thread::sleep_for(wait);
    }
    const auto end = Clock::now();

    // 验证和统计都放在计时区间外，单独核对每个请求，避免错误互相抵消。
    if (result != expected(n)) {
        std::fprintf(stderr, "wrong sum for n=%" PRIu64 "\n", n);
        std::exit(EXIT_FAILURE);
    }
    times.compute_us += Microseconds(done - start).count();
    times.total_us += Microseconds(end - start).count();
    times.checksum += result;
}

inline std::pair<Timing, Timing> compare(std::chrono::microseconds wait) {
    for (U64 n = 0; n <= 5; ++n) {
        if (compute_slow(n) != expected(n) || compute_fast(n) != expected(n)) {
            std::fprintf(stderr, "boundary check failed for n=%" PRIu64 "\n", n);
            std::exit(EXIT_FAILURE);
        }
    }

    Timing slow, fast;
    for (U64 n = 400000; n < 400100; ++n) {
        // 同一个 n 交给两种算法，轮流先跑，减少顺序对结果的影响。
        if (n % 2 == 0) {
            measure(slow, compute_slow, n, wait);
            measure(fast, compute_fast, n, wait);
        } else {
            measure(fast, compute_fast, n, wait);
            measure(slow, compute_slow, n, wait);
        }
    }
    if (slow.compute_us <= 0 || fast.compute_us <= 0) {
        std::fputs("clock resolution too low\n", stderr);
        std::exit(EXIT_FAILURE);
    }
    std::printf("100 inputs, checksums: slow %" PRIu64 ", fast %" PRIu64 "\n", slow.checksum,
                fast.checksum);
    return {slow, fast};
}

#pragma once

#include <chrono>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

using Word = std::uint32_t;
using Sequence = std::vector<Word>;
constexpr std::size_t kCount = 10'000'000;

// 两个程序共用同一段计时代码。生成序列、打印和核对结果都在计时区间外。
template <class Run>
bool measure(const char* name, const char* pattern, const Sequence& seq, Word expected, Run run) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const Word s = run(seq);
    const auto stop = Clock::now();

    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(stop - start);
    std::printf("%s %s: %lld us, s=%" PRIu32 "\n", name, pattern,
                static_cast<long long>(us.count()), s);
    if (s != expected) {
        std::fprintf(stderr, "expected s=%" PRIu32 "\n", expected);
        return false;
    }
    return true;
}

template <class Run> int benchmark(const char* name, Run run) {
    // 期望值用 64 位整数逐步计算、每步取模 2^32 得到。
    Sequence seq(kCount);
    std::mt19937 rng(1);
    for (auto& which : seq) {
        which = rng() % 3u;
    }
    if (!measure(name, "random", seq, 4'233'132'378u, run)) {
        return 1;
    }

    for (std::size_t i = 0; i < seq.size(); ++i) {
        seq[i] = i % 3u;
    }
    if (!measure(name, "periodic", seq, 4'294'967'294u, run)) {
        return 1;
    }

    seq.assign(kCount, 0u);
    return measure(name, "add_only", seq, 30'000'000u, run) ? 0 : 1;
}

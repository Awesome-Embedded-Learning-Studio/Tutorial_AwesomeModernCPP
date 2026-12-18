// primer 24「缓存行、预取与局部性」配套实验
// 实验一：一条依赖链绕随机环走，工作集从小到大，量每次访问的延迟
// 实验二：两百万个 int，vector 顺序读、list 顺序读、vector 随机读，比耗时
// 编译：g++ -std=c++23 -O2 primer_24_cache_locality.cpp -o primer_24_cache_locality

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <list>
#include <numeric>
#include <random>
#include <vector>

using Clock = std::chrono::steady_clock;

static volatile long long sink = 0;

int main() {
    std::printf("== 实验一：工作集与一次依赖访问的延迟 ==\n");
    std::mt19937 rng(42);
    for (int n : {1024, 8192, 65536, 1048576, 16777216}) {
        std::vector<int> order(static_cast<std::size_t>(n));
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), rng);
        std::vector<int> next(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            next[order[i]] = order[(i + 1) % n];

        long long steps = std::max<long long>(n, 1LL << 24);
        int cur = 0;
        long long s = 0;
        auto t0 = Clock::now();
        for (long long k = 0; k < steps; ++k) {
            s += next[cur];
            cur = next[cur];
        }
        auto t1 = Clock::now();
        sink = s;
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / steps;
        std::printf("  N=%8d  %7.2f ns/次访问\n", n, ns);
    }

    std::printf("\n== 实验二：两百万个 int，三种走法 ==\n");
    constexpr int N = 2000000;
    std::vector<int> seq(N);
    std::iota(seq.begin(), seq.end(), 1);
    std::list<int> lst(seq.begin(), seq.end());
    std::vector<int> perm(seq.size());
    std::iota(perm.begin(), perm.end(), 0);
    std::shuffle(perm.begin(), perm.end(), rng);

    auto measure = [](auto&& body, const char* tag) {
        double best = 1e30;
        for (int r = 0; r < 5; ++r) {
            auto t0 = Clock::now();
            long long s = body();
            auto t1 = Clock::now();
            sink = s;
            double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
            best = std::min(best, ms);
        }
        std::printf("  %-28s %7.2f ms\n", tag, best);
    };

    measure(
        [&] {
            long long s = 0;
            for (int x : seq)
                s += x;
            return s;
        },
        "vector 顺序读");
    measure(
        [&] {
            long long s = 0;
            for (int x : lst)
                s += x;
            return s;
        },
        "list 顺序读");
    measure(
        [&] {
            long long s = 0;
            for (int idx : perm)
                s += seq[static_cast<std::size_t>(idx)];
            return s;
        },
        "vector 随机读");

    std::printf("\nsink=%lld\n", sink);
}

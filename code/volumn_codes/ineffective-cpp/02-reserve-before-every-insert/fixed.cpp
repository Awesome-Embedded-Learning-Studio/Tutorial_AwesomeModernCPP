// Ineffective C++ 02 的修法
//
// 思路:reserve 只在事先知道总量的时候调一次;不知道总量就什么都不做，
// 让 vector 按倍增自己长。两种写法都不再在循环里碰容量。

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

static long g_allocs = 0;
static long g_moves = 0;

void* operator new(std::size_t n) {
    ++g_allocs;
    return std::malloc(n);
}
void operator delete(void* p) noexcept {
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

struct Tracked {
    int v;
    explicit Tracked(int x) : v(x) {}
    Tracked(const Tracked& o) : v(o.v) {}
    Tracked(Tracked&& o) noexcept : v(o.v) { ++g_moves; }
};

int main(int argc, char** argv) {
    const int n = argc > 1 ? std::atoi(argv[1]) : 10000;

    // 修法一:知道总量就一次预留
    g_allocs = g_moves = 0;
    {
        std::vector<Tracked> v;
        const auto t0 = std::chrono::steady_clock::now();
        v.reserve(n);
        for (int i = 0; i < n; ++i)
            v.emplace_back(i);
        const auto t1 = std::chrono::steady_clock::now();
        std::printf("reserve once:      n=%6d allocs=%6ld moves=%9ld ms=%8.3f\n", n, g_allocs,
                    g_moves, std::chrono::duration<double, std::milli>(t1 - t0).count());
    }

    // 修法二:不知道总量，什么都不做，靠倍增
    g_allocs = g_moves = 0;
    {
        std::vector<Tracked> v;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i)
            v.emplace_back(i);
        const auto t1 = std::chrono::steady_clock::now();
        std::printf("natural growth:    n=%6d allocs=%6ld moves=%9ld ms=%8.3f\n", n, g_allocs,
                    g_moves, std::chrono::duration<double, std::milli>(t1 - t0).count());
    }

    std::printf("no reserve call inside a loop\n");
    return 0;
}

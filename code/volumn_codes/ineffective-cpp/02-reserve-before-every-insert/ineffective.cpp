// Ineffective C++ 02 - 每次插入前都 reserve，和一次预留、自然增长相比
//
// 写这段代码的人听说 vector 扩容会搬移元素，于是每次插入之前都把容量预留到
// 刚好够用的位置，以为这样就不会再扩容。实际情况正好相反:容量恰好等于 size 的
// 时候，下一次插入必然扩容，每插一个元素就要重新分配一次并搬移全部已有元素。
//
// 用法: ./ineffective [元素个数，默认 10000]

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

    // 模式一:每次插入前都 reserve(size + 1)
    g_allocs = g_moves = 0;
    {
        std::vector<Tracked> v;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) {
            v.reserve(v.size() + 1); // 容量恰好等于 size，下一次插入必然扩容
            v.emplace_back(i);
        }
        const auto t1 = std::chrono::steady_clock::now();
        std::printf("reserve every time: n=%6d allocs=%6ld moves=%9ld ms=%8.3f\n", n, g_allocs,
                    g_moves, std::chrono::duration<double, std::milli>(t1 - t0).count());
    }

    // 模式二:自然增长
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

    return 0;
}

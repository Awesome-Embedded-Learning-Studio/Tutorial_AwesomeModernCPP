// Ineffective C++ 23 - 一千个连接，每个缓冲区都开到 1 MB
//
// 写这段代码的人要给一千个网络连接各备一个接收缓冲区，怕不够用，每个都开到 1 MB。
// 可实际平均每个连接只用 4 KB，峰值也就几十 KB。一千个 1 MB 是 1 GB，
// 建这些缓冲区要 284 到 462 毫秒(三遍波动大)，之后绝大部分永远碰不到。
// 按需增长(不够才长到需要的长度)的话总共 4 MB，建 1 毫秒上下，整个生命周期 43 微秒。
// 省下的那几次扩容（每个连接生命周期里也就两三回）换 1 GB 的常驻内存，不值。
//
// 用法: ./ineffective   (一千个连接各开 1 MB 缓冲区，打印分配和耗时)

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <vector>
#if defined(_WIN32)
#    include <malloc.h>
#endif

// GCC 16 对 aligned_alloc 配 free 报 -Wmismatched-new-delete，是一对合法组合，这里关掉
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
// Windows CRT(MSVC 与 mingw)不提供 std::aligned_alloc，等价是 _aligned_malloc，释放须配对
// _aligned_free
static void* alloc_aligned(std::size_t n) {
#if defined(_WIN32)
    return _aligned_malloc(n, alignof(std::max_align_t));
#else
    return std::aligned_alloc(alignof(std::max_align_t), n);
#endif
}
static void free_aligned(void* p) noexcept {
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
static long g_allocs = 0, g_bytes = 0;
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += static_cast<long>(sz);
    void* p = alloc_aligned((sz + 15) & ~size_t(15));
    if (p)
        return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
    free_aligned(p);
}
void operator delete(void* p, std::size_t) noexcept {
    free_aligned(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept {
    free_aligned(p);
}

int main() {
    constexpr int CONNS = 1000;
    std::mt19937 rng(9);

    g_allocs = 0;
    g_bytes = 0;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::vector<char>> bufs(CONNS);
    for (auto& b : bufs)
        b.resize(1024 * 1024); // 全开 1 MB
    auto t1 = std::chrono::steady_clock::now();
    std::printf("max-buffers: allocs=%ld bytes=%ld (%.0f MB) build=%lld us\n", g_allocs, g_bytes,
                static_cast<double>(g_bytes) / 1e6,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    long long touched = 0;
    t0 = std::chrono::steady_clock::now();
    for (auto& b : bufs) {
        int n = 1000 + static_cast<int>(rng() % 7000); // 实际平均写 4 KB
        for (int i = 0; i < n; ++i)
            b[i] = 1;
        touched += n;
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("max-buffers: write ~4KB each: %lld us (touched=%lld)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                touched);
    return 0;
}

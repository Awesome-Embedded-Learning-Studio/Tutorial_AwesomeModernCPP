// Ineffective C++ 23 的修法
//
// 初始 4 KB，不够再按需增长。

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <vector>
#if defined(_WIN32)
#    include <malloc.h>
#endif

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
        b.resize(4096); // 初始 4 KB
    auto t1 = std::chrono::steady_clock::now();
    std::printf("grow-buffers: allocs=%ld bytes=%ld (%.0f MB) build=%lld us\n", g_allocs, g_bytes,
                static_cast<double>(g_bytes) / 1e6,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    long long touched = 0;
    t0 = std::chrono::steady_clock::now();
    for (auto& b : bufs) {
        int n = 1000 + static_cast<int>(rng() % 7000);
        if (static_cast<size_t>(n) > b.size())
            b.resize(n); // 不够才长
        for (int i = 0; i < n; ++i)
            b[i] = 1;
        touched += n;
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("grow-buffers: write ~4KB each: %lld us (touched=%lld)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                touched);
    return 0;
}

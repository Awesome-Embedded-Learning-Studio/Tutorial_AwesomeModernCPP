// Ineffective C++ 22 的修法
//
// 排序的 vector<pair<string_view, int>>，一次分配，二分查询。

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <string>
#include <string_view>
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
    constexpr int N = 1000000;
    std::vector<std::string> keys(N);
    std::mt19937 rng(11);
    for (auto& k : keys)
        k = "user_" + std::to_string(rng() % 10000000);

    g_allocs = 0;
    g_bytes = 0;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::pair<std::string_view, int>> idx;
    idx.reserve(N);
    for (int i = 0; i < N; ++i)
        idx.emplace_back(keys[i], i);
    std::sort(idx.begin(), idx.end());
    auto t1 = std::chrono::steady_clock::now();
    std::printf("sorted vector build: %lld us, allocs=%ld bytes=%ld (%.1f MB)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                g_allocs, g_bytes, static_cast<double>(g_bytes) / 1e6);

    auto it = std::lower_bound(idx.begin(), idx.end(), keys[500000],
                               [](const auto& a, const auto& b) { return a.first < b; });
    std::printf("lookup keys[500000]: found=%d\n", it != idx.end() && it->first == keys[500000]);
    return 0;
}

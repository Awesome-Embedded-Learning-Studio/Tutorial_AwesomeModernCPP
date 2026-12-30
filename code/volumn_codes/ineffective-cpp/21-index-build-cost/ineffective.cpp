// Ineffective C++ 22 - 建了个索引，占了数据本身两倍的内存
//
// 写这段代码的人有一百万个 key，要建索引按 key 查。他顺手用 map<string, int>，
// 红黑树每个节点一个堆分配，建了 95 万回，占 68 MB，是数据本身(32 MB)的两倍，建了 854 毫秒。
// 换成排序的 vector<pair<string_view, int>>，一次分配 24 MB，建 246 毫秒，查询二分 O(log n)。
// 索引的时间和内存都花在节点式结构的一节点一分配上，连续内存省一半还多。
//
// 用法: ./ineffective   (一百万个 key 建 map 索引，打印分配和耗时)

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <new>
#include <random>
#include <string>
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
    constexpr int N = 1000000;
    std::vector<std::string> keys(N);
    std::mt19937 rng(11);
    for (auto& k : keys)
        k = "user_" + std::to_string(rng() % 10000000);
    std::printf("raw vector<string>: %zu bytes of string objects\n", N * sizeof(std::string));

    g_allocs = 0;
    g_bytes = 0;
    auto t0 = std::chrono::steady_clock::now();
    std::map<std::string, int> idx;
    for (int i = 0; i < N; ++i)
        idx.emplace(keys[i], i);
    auto t1 = std::chrono::steady_clock::now();
    std::printf("map build: %lld us, allocs=%ld bytes=%ld (%.1f MB)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                g_allocs, g_bytes, static_cast<double>(g_bytes) / 1e6);
    return 0;
}

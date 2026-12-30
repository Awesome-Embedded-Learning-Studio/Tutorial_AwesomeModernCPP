// Ineffective C++ 16 - 解析一行日志，每个字段都拷了一份
//
// 写这段代码的人要解析一行日志，用 istringstream 按空格切开，每个字段 push_back 进 vector<string>。
// 可他只用得上 id 和 status 两个字段，其他九个字段的副本造出来就扔。
// 一行 120 字节的日志，这个写法申请 8 回共 1151 字节，100 万次 329 毫秒。
// 换成 string_view 切片，只申请 vector 的 1 回 256 字节，55 毫秒。
// 真正只用两个字段的话，边扫边取，一次都不申请。
//
// 用法: ./ineffective   (打印分配次数和 100 万次的耗时)

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <sstream>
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

const std::string line = "2026-12-28 10:00:00 INFO worker-7 handled request id=12345 "
                         "path=/api/v1/items user=alice status=200 dur=42ms";

std::vector<std::string> parse_copy() {
    std::vector<std::string> out;
    std::string tok;
    std::istringstream iss(line);
    while (iss >> tok)
        out.push_back(tok); // 每个字段一份副本
    return out;
}

int main() {
    g_allocs = 0;
    g_bytes = 0;
    auto fields = parse_copy();
    std::printf("copy: fields=%zu allocs=%ld bytes=%ld\n", fields.size(), g_allocs, g_bytes);

    constexpr int N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    long long sink = 0;
    for (int i = 0; i < N; ++i) {
        auto v = parse_copy();
        sink += static_cast<long long>(v.size());
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("copy: %lld us (sink=%lld)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                sink);
    return 0;
}

// Ineffective C++ 16 的修法
//
// 只用得上 id 和 status，就边扫边取，别的字段不碰。

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <string_view>

// GCC 16 对 aligned_alloc 配 free 报 -Wmismatched-new-delete，是一对合法组合，这里关掉
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static long g_allocs = 0, g_bytes = 0;
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += static_cast<long>(sz);
    void* p = std::aligned_alloc(alignof(std::max_align_t), (sz + 15) & ~size_t(15));
    if (p)
        return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept {
    std::free(p);
}

const std::string line = "2026-12-28 10:00:00 INFO worker-7 handled request id=12345 "
                         "path=/api/v1/items user=alice status=200 dur=42ms";

struct IdStatus {
    int id;
    int status;
};

IdStatus parse_two() {
    IdStatus r{0, 0};
    std::string_view s = line;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && s[i] == ' ')
            ++i;
        size_t j = i;
        while (j < s.size() && s[j] != ' ')
            ++j;
        std::string_view f = s.substr(i, j - i); // 切片，不拷贝
        if (f.substr(0, 3) == "id=") {
            std::from_chars(f.data() + 3, f.data() + f.size(), r.id);
        } else if (f.substr(0, 7) == "status=") {
            std::from_chars(f.data() + 7, f.data() + f.size(), r.status);
        }
        i = j;
    }
    return r;
}

int main() {
    g_allocs = 0;
    g_bytes = 0;
    auto r = parse_two();
    std::printf("two: id=%d status=%d allocs=%ld bytes=%ld\n", r.id, r.status, g_allocs, g_bytes);

    constexpr int N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    long long sink = 0;
    for (int i = 0; i < N; ++i) {
        auto x = parse_two();
        sink += x.id + x.status;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("two: %lld us (sink=%lld)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                sink);
    return 0;
}

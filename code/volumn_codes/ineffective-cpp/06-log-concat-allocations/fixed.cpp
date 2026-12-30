// Ineffective C++ 15 的修法
//
// 先 reserve 再 append，临时 string 一个都不造，只申请一回。

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

static long g_allocs = 0, g_bytes = 0;
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += static_cast<long>(sz);
    if (void* p = std::malloc(sz))
        return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

std::string log_line_append(const std::string& level, int code, const std::string& msg) {
    std::string s;
    s.reserve(level.size() + msg.size() + 32); // 一次预留
    s += '[';
    s += level;
    s += "] code=";
    s += std::to_string(code);
    s += " msg=";
    s += msg;
    s += '\n';
    return s;
}

int main() {
    const std::string level = "INFO";
    const std::string msg = "connection reset by peer while reading header";
    g_allocs = 0;
    g_bytes = 0;
    std::string a = log_line_append(level, 42, msg);
    std::printf("append: allocs=%ld bytes=%ld len=%zu\n", g_allocs, g_bytes, a.size());

    constexpr int N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        auto s = log_line_append(level, 42, msg);
        (void)s;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("append: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}

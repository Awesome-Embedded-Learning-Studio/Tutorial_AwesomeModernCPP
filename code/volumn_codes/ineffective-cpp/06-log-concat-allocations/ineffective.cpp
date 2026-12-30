// Ineffective C++ 15 - 拼一条日志，申请了三回内存
//
// 写这段代码的人用 + 拼日志行，看着最顺手。可每个 + 都产生一个临时 string，
// 临时 string 超过 SSO 就得申请内存。这条 65 字节的日志，+ 版本申请 3 回共 225 字节，
// reserve 加 append 的版本只申请 1 回 82 字节，耗时也是 + 版本的 2.6 倍。
// -O2 不会把它优化掉，-Wall 也不报。
//
// 用法: ./ineffective   (打印分配次数和 100 万次的耗时)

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

std::string log_line_plus(const std::string& level, int code, const std::string& msg) {
    return "[" + level + "] code=" + std::to_string(code) + " msg=" + msg +
           "\n"; // 每个都造一个临时
}

int main() {
    const std::string level = "INFO";
    const std::string msg = "connection reset by peer while reading header";
    g_allocs = 0;
    g_bytes = 0;
    std::string a = log_line_plus(level, 42, msg);
    std::printf("plus: allocs=%ld bytes=%ld len=%zu\n", g_allocs, g_bytes, a.size());

    constexpr int N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        auto s = log_line_plus(level, 42, msg);
        (void)s;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("plus: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}

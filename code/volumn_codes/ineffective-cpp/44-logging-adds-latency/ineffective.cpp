// Ineffective C++ 45 - 打开日志之后，每个请求慢了 40 倍
//
// 写这段代码的人有一个请求处理函数，里面 20 处 LOG_INFO。日志关着的时候用 if (g_log) 挡住，
// 可每处 LOG 的参数还是算了:字符串拼接、to_string、读时间戳，一次都不省。
// 而且每处 LOG 都直接 fprintf 到文件，20 次 fprintf 就是 20 次系统调用。
// 日志关着:每请求 1 微秒。开着:每请求 42 微秒。
//
// 用法: ./ineffective [on|off]   (10 万次请求，打印总耗时)

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

bool g_log = false;

#define LOG_INFO(msg)                                           \
    do {                                                        \
        if (g_log) {                                            \
            std::time_t t = std::time(nullptr);                 \
            std::fprintf(stderr, "[%ld] %s\n", (long)t, (msg)); \
        }                                                       \
    } while (0)

std::string handle(int id) {
    std::string r = "req_" + std::to_string(id);
    LOG_INFO(("enter " + r).c_str()); // 参数在 if 外面就拼好了
    int a = id * 2;
    LOG_INFO(("a=" + std::to_string(a)).c_str());
    int b = a + 7;
    LOG_INFO(("b=" + std::to_string(b)).c_str());
    std::string c = r + "_x";
    LOG_INFO(("c=" + c).c_str());
    int d = b * 3;
    LOG_INFO(("d=" + std::to_string(d)).c_str());
    std::string e = c + std::to_string(d);
    LOG_INFO(("e=" + e).c_str());
    // ... 省略 14 处同款
    for (int i = 0; i < 14; ++i)
        LOG_INFO(("step" + std::to_string(i) + "=" + e).c_str());
    LOG_INFO(("exit " + e).c_str());
    return e;
}

int main(int argc, char** argv) {
    g_log = argc > 1 && std::string(argv[1]) == "on";
    constexpr int N = 100000;
    auto t0 = std::chrono::steady_clock::now();
    std::string last;
    for (int i = 0; i < N; ++i)
        last = handle(i);
    auto t1 = std::chrono::steady_clock::now();
    std::printf("log %s: %lld us for %d requests (%.2f us/req), last=%s\n", g_log ? "on " : "off",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                N,
                static_cast<double>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()) /
                    N,
                last.c_str());
    return 0;
}

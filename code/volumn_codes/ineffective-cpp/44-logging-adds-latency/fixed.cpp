// Ineffective C++ 45 的修法
//
// 参数惰性求值(lambda 延迟拼接)，日志关着一个字符串都不拼。
// 输出用缓冲，20 条日志攒在一起一次 write。

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

bool g_log = false;
std::vector<std::string> g_buf;

template <class F> void LOG_INFO(F make_msg) {
    if (g_log)
        g_buf.push_back(make_msg()); // 开着才调 make_msg
}

std::string handle(int id) {
    std::string r = "req_" + std::to_string(id);
    LOG_INFO([&] { return "enter " + r; });
    int a = id * 2;
    LOG_INFO([&] { return "a=" + std::to_string(a); });
    int b = a + 7;
    LOG_INFO([&] { return "b=" + std::to_string(b); });
    std::string c = r + "_x";
    LOG_INFO([&] { return "c=" + c; });
    int d = b * 3;
    LOG_INFO([&] { return "d=" + std::to_string(d); });
    std::string e = c + std::to_string(d);
    LOG_INFO([&] { return "e=" + e; });
    for (int i = 0; i < 14; ++i)
        LOG_INFO([&] { return "step" + std::to_string(i) + "=" + e; });
    LOG_INFO([&] { return "exit " + e; });
    return e;
}

int main(int argc, char** argv) {
    g_log = argc > 1 && std::string(argv[1]) == "on";
    constexpr int N = 100000;
    auto t0 = std::chrono::steady_clock::now();
    std::string last;
    for (int i = 0; i < N; ++i) {
        last = handle(i);
        if (g_log && g_buf.size() > 1000) { // 攒够 1000 条一次写出
            for (auto& s : g_buf)
                std::fputs(s.c_str(), stderr);
            g_buf.clear();
        }
    }
    if (g_log)
        for (auto& s : g_buf)
            std::fputs(s.c_str(), stderr);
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

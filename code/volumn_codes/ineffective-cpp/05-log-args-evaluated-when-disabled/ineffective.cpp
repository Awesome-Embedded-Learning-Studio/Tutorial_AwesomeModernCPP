// Ineffective C++ 03 - 关掉调试日志后，参数还是被算了 3000 次
//
// 写这段代码的人想要的是一个可以关的调试日志:级别设到 info，debug 日志就不该有任何开销。
// log_debug 函数里面确实先查了级别，关着就 return，一行都不打。
// 可它的参数是普通函数参数，C++ 规定实参在调用之前全部求值，求完了才进函数。
// format_pair(expensive(i), expensive(i + 1)) 这一句在进 log_debug 之前就跑完了：
// 1000 次循环，expensive 调了 2000 次，format_pair 调了 1000 次，申请了 1000 个临时 string。
// 日志关着，这些活一样没少干。-O2 也不会把它们优化掉，计数器有副作用，编译器不敢删。
//
// 用法: ./ineffective [日志级别，默认 1(info，debug 关着)]
//       传 0 把 debug 打开，能看到日志确实在打。

#include <cstdio>
#include <cstdlib>
#include <string>

int g_level = 1; // 0=debug 开着，1=info(debug 关着)

int expensive_calls = 0;
int expensive(int x) {
    ++expensive_calls;
    return x * 2;
}

int format_calls = 0;
std::string format_pair(int a, int b) {
    ++format_calls;
    return std::to_string(a) + "," + std::to_string(b);
}

void log_debug(const std::string& msg) {
    if (g_level > 0)
        return; // 级别关着，直接走
    std::printf("[debug] %s\n", msg.c_str());
}

int main(int argc, char** argv) {
    g_level = argc > 1 ? std::atoi(argv[1]) : 1;
    for (int i = 0; i < 1000; ++i) {
        log_debug(format_pair(expensive(i), expensive(i + 1)));
    }
    std::printf("expensive called %d times, format called %d times\n", expensive_calls,
                format_calls);
    return 0;
}

// Ineffective C++ 03 的修法
//
// 把「级别够不够」的判断挪到调用点，用宏包一层。宏展开后是
// if (g_level == 0) log_debug_impl(format_pair(expensive(i), expensive(i + 1)));
// 参数在 if 里面，级别关着就压根不求值。1000 次循环，expensive 和 format_pair 都是 0 次。
//
// 宏的代价是名字不进作用域、参数要加括号，这是 C++ 里日志库几乎都用宏的原因。
// C++ 标准库自己没有日志，fmt/spdlog 这类库用的也是「先判级别再格式化」的路子。

#include <cstdio>
#include <cstdlib>
#include <string>

int g_level = 1;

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

void log_debug_impl(const std::string& msg) {
    std::printf("[debug] %s\n", msg.c_str());
}

#define LOG_DEBUG(expr)           \
    do {                          \
        if (g_level == 0)         \
            log_debug_impl(expr); \
    } while (0)

int main(int argc, char** argv) {
    g_level = argc > 1 ? std::atoi(argv[1]) : 1;
    for (int i = 0; i < 1000; ++i) {
        LOG_DEBUG(format_pair(expensive(i), expensive(i + 1)));
    }
    std::printf("expensive called %d times, format called %d times\n", expensive_calls,
                format_calls);
    return 0;
}

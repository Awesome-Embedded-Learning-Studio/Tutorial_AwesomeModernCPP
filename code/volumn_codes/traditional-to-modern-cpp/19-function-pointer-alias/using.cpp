// C++11 的 using 别名，加 auto 和 lambda
#include <cstdio>
#include <string>

using sig_handler = void (*)(int, const char*); // 函数指针别名
using sig_table_t = sig_handler[10];            // 数组别名

void on_int(int sig, const char* name) {
    std::printf("int handler %d %s\n", sig, name);
}
void on_term(int sig, const char* name) {
    std::printf("term handler %d %s\n", sig, name);
}

sig_table_t sig_table;

// C++ 的另一条路:std::function，能装 lambda 和函数对象
#include <functional>
std::function<void(int, const char*)> handlers[2];

int main() {
    sig_table[0] = on_int;
    sig_table[1] = on_term;
    sig_table[0](2, "SIGINT");
    sig_table[1](15, "SIGTERM");

    handlers[0] = [](int sig, const char* name) {
        std::printf("lambda handler %d %s\n", sig, name);
    };
    handlers[0](9, "SIGKILL");
    return 0;
}

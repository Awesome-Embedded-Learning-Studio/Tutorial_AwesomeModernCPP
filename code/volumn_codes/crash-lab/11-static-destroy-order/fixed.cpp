// 崩溃实验室 14 的修法
//
// 上一版把 g_buf 改成函数内静态局部变量，以为它能活得比 g_writer 久。
// 实测不行:静态局部变量的析构是在 main 里第一次调用时通过 atexit 登记的，
// 比编译期就登记进 .fini_array 的 g_writer 晚，exit 按登记逆序跑，它反而先析构。
// 主控试过，ASAN 照样报 heap-use-after-free。
//
// 真正的修法:析构函数里不碰任何别的对象。g_writer 想在退出前做的那件事，
// 要么改成 main 里显式调一个 flush()，要么让 g_writer 自己拥有它要写的东西。

#include <cstdio>
#include <string>

std::string g_buf = std::string(64, 'x');

struct Writer {
    std::string owned = g_buf; // 自己持有一份副本，析构时只碰自己的东西
    ~Writer() {
        owned[0] = '!';
        std::printf("writer done, owned[0]=%c, g_buf[0]=%c(没碰)\n", owned[0], g_buf[0]);
    }
};

Writer g_writer;

int main() {
    std::printf("main returning\n");
    return 0;
}

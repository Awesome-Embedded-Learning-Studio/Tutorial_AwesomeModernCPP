// 崩溃实验室 21 - main 里开 40 MB 局部数组
//
// 栈默认 8 MB（ulimit -s 8192），40 MB 的局部数组在函数序言里就扣栈（subq $41943056, %rsp），
// 栈指针整个落到栈区外面。sub rsp 本身只改寄存器不碰内存，不触发页错误，
// 真正崩的是序言之后第一条越界访问：call printf 把返回地址压到 rsp 下方约 40 MB 处。
// 退出码 139，main 的第一行 printf 都没打出来。GDB 里 bt 只有一帧 #0 main() at crash.cpp:13，
// 停在那条 call 上。-Wall -Wextra 不报，要显式 -Wframe-larger-than=8192 才报。

#include <cstdio>

int main() {
    char buf[40 * 1024 * 1024];
    std::printf("first line, buf=%p\n", static_cast<void*>(buf));
    buf[0] = 1;
    return buf[0];
}

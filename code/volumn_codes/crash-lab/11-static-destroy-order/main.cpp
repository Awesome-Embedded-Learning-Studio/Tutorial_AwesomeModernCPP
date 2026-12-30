// 崩溃实验室 14 - main 什么都不做
//
// 这一案的 bug 发生在 main 返回之后。ASAN 报告的栈里没有 main 帧，
// 从 Writer::~Writer() 一路是 exit、__libc_start_main、_start。

#include <cstdio>

int main() {
    std::printf("main returning\n");
    return 0;
}

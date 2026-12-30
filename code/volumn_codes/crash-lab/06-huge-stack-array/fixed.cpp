// 崩溃实验室 21 的修法
//
// 大块内存放堆上，std::vector 或者 new 都行。堆不受栈大小限制。

#include <cstdio>
#include <vector>

int main() {
    std::vector<char> buf(40 * 1024 * 1024); // 堆上
    std::printf("first line, buf=%p\n", static_cast<void*>(buf.data()));
    buf[0] = 1;
    return buf[0];
}

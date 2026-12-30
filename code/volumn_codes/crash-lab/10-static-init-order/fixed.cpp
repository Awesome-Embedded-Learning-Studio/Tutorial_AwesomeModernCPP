// 崩溃实验室 13 的修法
//
// 把「另一个翻译单元的全局对象」换成「本翻译单元里按需构造的对象」。
// 函数里的静态局部变量在第一次执行到它的那一行时构造，谁先调谁先造，
// 不受链接顺序影响。

#include <cstdio>
#include <vector>

const std::vector<int>& table() {
    static const std::vector<int> t = {7, 8, 9}; // 第一次调用时才构造
    return t;
}

int main() {
    int first = table().front(); // 到这一行 table() 才构造，顺序是我们定的
    std::printf("first=%d\n", first);
    return 0;
}

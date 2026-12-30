// 跨作用域清理:C 的 goto 跳出循环也不调析构(C 里没析构所以没事)，C++ 的 goto 跳过初始化编不过
#include <cstdio>

struct D {
    ~D() { std::puts("  D destructed"); }
};

int main() {
    // goto 跳出作用域,C++ 会调析构
    {
        D d;
        goto out;
    }
out:
    std::puts("  after goto out");
    return 0;
}

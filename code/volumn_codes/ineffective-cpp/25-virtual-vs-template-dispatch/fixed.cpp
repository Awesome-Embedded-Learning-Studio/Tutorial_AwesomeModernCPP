// Ineffective C++ 25：模板加 switch 版。操作类型在编译时确定，操作顺序由输入决定。
// GCC 16.2.1: g++ -std=c++17 -Wall -Wextra -O2 fixed.cpp -o /tmp/dispatch25-switch
// 运行 /tmp/dispatch25-switch，每组的 s 应与 benchmark.hpp 中的期望值相同。
// https://timsong-cpp.github.io/cppwp/n4659/stmt.switch#5

#include "benchmark.hpp"

struct Add {
    Word apply(Word x) const { return x + 3u; }
};

struct Mul {
    Word apply(Word x) const { return x * 2u; }
};

struct Xor {
    Word apply(Word x) const { return x ^ 7u; }
};

template <class A, class B, class C> Word run(A a, B b, C c, const Sequence& seq) {
    Word s = 0;
    for (Word which : seq) {
        switch (which) {
            case 0:
                s = a.apply(s);
                break;
            case 1:
                s = b.apply(s);
                break;
            default:
                s = c.apply(s);
                break;
        }
    }
    return s;
}

int main() {
    return benchmark("template+switch",
                     [](const Sequence& seq) { return run(Add{}, Mul{}, Xor{}, seq); });
}

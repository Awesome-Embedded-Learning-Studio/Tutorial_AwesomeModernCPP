// Ineffective C++ 25：虚函数版。用同一组操作序列和 fixed.cpp 对照。
// GCC 16.2.1: g++ -std=c++17 -Wall -Wextra -O2 ineffective.cpp -o /tmp/dispatch25-virtual
// 运行 /tmp/dispatch25-virtual，每组的 s 应与 benchmark.hpp 中的期望值相同。
// https://timsong-cpp.github.io/cppwp/n4659/expr.call#1

#include "benchmark.hpp"

struct Op {
    virtual ~Op() = default;
    virtual Word apply(Word x) const = 0;
};

struct Add : Op {
    Word apply(Word x) const override { return x + 3u; }
};

struct Mul : Op {
    Word apply(Word x) const override { return x * 2u; }
};

struct Xor : Op {
    Word apply(Word x) const override { return x ^ 7u; }
};

int main() {
    const Add add;
    const Mul mul;
    const Xor bit_xor;
    const Op* const ops[] = {&add, &mul, &bit_xor};

    return benchmark("virtual", [&ops](const Sequence& seq) {
        Word s = 0;
        for (Word which : seq) {
            s = ops[which]->apply(s);
        }
        return s;
    });
}

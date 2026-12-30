// Ineffective C++ 08 的修法
//
// 只有一个主人的对象用 unique_ptr，或者直接存值。
// 真要共享所有权的才用 shared_ptr，而且传参用 const shared_ptr&，别按值。
// 要在函数里临时用一下对象、不参与所有权，传裸指针或者引用。

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

struct Node {
    std::string name = "node";
};

// 不参与所有权:传引用
int depth_by_ref(const Node& n) {
    return static_cast<int>(n.name.size());
}

int main() {
    auto node = std::make_unique<Node>(); // 唯一所有权
    constexpr int N = 10000000;

    auto t0 = std::chrono::steady_clock::now();
    int s = 0;
    for (int i = 0; i < N; ++i)
        s += depth_by_ref(*node);
    auto t1 = std::chrono::steady_clock::now();
    auto by_ref = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    std::printf("N=%d\n", N);
    std::printf("unique + ref: %lld us (s=%d)\n", static_cast<long long>(by_ref), s);
    return 0;
}

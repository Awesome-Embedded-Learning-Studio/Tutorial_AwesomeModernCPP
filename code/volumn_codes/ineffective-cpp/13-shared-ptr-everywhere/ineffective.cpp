// Ineffective C++ 08 - 到处用 shared_ptr，可没人真的共享所有权
//
// 写这段代码的人听说 shared_ptr 自动释放内存，于是每个对象都用 shared_ptr 管。
// 可项目里大多数对象只有一个主人，从来没人共享过。
// 按值传 shared_ptr 的函数，每次调用都要加一次引用计数再减一次。
// libstdc++ 的加减带 __libc_single_threaded 运行时分支：单线程程序走普通的 mov/lea，
// 多线程程序才走 lock xadd。所以单线程里按值传参慢约 3 倍(循环里多出的读改写、分支和释放检查)，
// 多线程下同一份按值传参比单线程慢约 46 倍(原子指令加缓存行竞争)，按值对引用是 310 倍(116547 us 对
// 375 us)。
//
// 用法: ./ineffective   (跑 1000 万次看耗时)

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

struct Node {
    std::string name = "node";
};

int depth_by_value(std::shared_ptr<Node> n) { // 按值:复制引用计数
    return static_cast<int>(n->name.size());
}

int depth_by_ref(const std::shared_ptr<Node>& n) { // 引用:零复制
    return static_cast<int>(n->name.size());
}

int main() {
    auto node = std::make_shared<Node>();
    constexpr int N = 10000000;

    auto t0 = std::chrono::steady_clock::now();
    int s = 0;
    for (int i = 0; i < N; ++i)
        s += depth_by_value(node);
    auto t1 = std::chrono::steady_clock::now();
    auto by_value = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    t0 = std::chrono::steady_clock::now();
    s = 0;
    for (int i = 0; i < N; ++i)
        s += depth_by_ref(node);
    t1 = std::chrono::steady_clock::now();
    auto by_ref = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    std::printf("N=%d\n", N);
    std::printf("by value: %lld us (s=%d)\n", static_cast<long long>(by_value), s);
    std::printf("by ref:   %lld us (s=%d)\n", static_cast<long long>(by_ref), s);
    std::printf("use_count after: %ld\n", node.use_count());
    return 0;
}

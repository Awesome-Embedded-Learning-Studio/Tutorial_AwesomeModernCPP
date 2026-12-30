// Ineffective C++ 09 - 把成员都改成指针，复制贵了八倍
//
// 写这段代码的人想让对象小一点，于是把每个成员都改成指针，new 在堆上。
// 对象确实小了(sizeof 从 72 缩到 24)，可复制一次要三次堆分配加三次拷贝，
// 比直接存值慢 8 到 10 倍(g++ 和 clang 实测)。访问倒是没差，-O2 下编译器把读取提到了循环外面，
// 指针解引用的那一次间接被循环不变量提升免费掉了。
// 成员指针化只在对象真的大(几 KB 以上)而且复制频繁的时候才亏，
// 小对象直接存值，要缩小 sizeof 用 pimpl 把所有指针收成一个。
//
// 用法: ./ineffective   (复制 100 万次，访问 1000 万次)

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

struct ByValue {
    std::string a = "hello", b = "world";
    int n = 42;
};

struct ByPointer {
    std::string* a;
    std::string* b;
    int* n;
    ByPointer() : a(new std::string("hello")), b(new std::string("world")), n(new int(42)) {}
    ByPointer(const ByPointer& o)
        : a(new std::string(*o.a)), b(new std::string(*o.b)), n(new int(*o.n)) {}
    ~ByPointer() {
        delete a;
        delete b;
        delete n;
    }
};

int main(int argc, char** argv) {
    constexpr int N = 1000000;
    int k = argc > 1 ? std::atoi(argv[1]) : 1;
    ByValue v0;
    v0.n = k;
    ByPointer p0;
    *p0.n = k;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        ByValue v = v0;
        (void)v;
    }
    auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        ByPointer p = p0;
        (void)p;
    }
    auto t2 = std::chrono::steady_clock::now();
    std::printf("copy x%d: by value %lld us, by pointer %lld us\n", N,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count()));

    volatile long long sink = 0; // volatile 防编译器折叠循环
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N * 10; ++i)
        sink += v0.n;
    t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < N * 10; ++i)
        sink += *p0.n;
    t2 = std::chrono::steady_clock::now();
    std::printf("access x%d: by value %lld us, by pointer %lld us\n", N * 10,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count()));

    std::printf("sizeof: by value %zu, by pointer %zu\n", sizeof(ByValue), sizeof(ByPointer));
    std::printf("sink=%lld\n", static_cast<long long>(sink));
    return 0;
}

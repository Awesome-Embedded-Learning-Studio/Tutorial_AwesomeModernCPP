// Ineffective C++ 09 的修法
//
// 小对象直接存值。真要缩小 sizeof(比如 ABI 稳定、大对象按值传递)，用 pimpl:
// 所有私有成员收进一个 impl 结构体，类里只留一个 unique_ptr<impl>。
// 复制一次只有一次堆分配，sizeof 缩到一个指针。

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

struct Impl {
    std::string a = "hello", b = "world";
    int n = 42;
};

struct Pimpl {
    std::unique_ptr<Impl> impl = std::make_unique<Impl>();
    Pimpl() = default;
    Pimpl(const Pimpl& o) : impl(std::make_unique<Impl>(*o.impl)) {}
    Pimpl& operator=(const Pimpl& o) {
        impl = std::make_unique<Impl>(*o.impl);
        return *this;
    }
    int n() const { return impl->n; }
};

int main() {
    constexpr int N = 1000000;
    Pimpl p0;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        Pimpl p = p0;
        (void)p;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("copy x%d: pimpl %lld us\n", N,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("sizeof: pimpl %zu\n", sizeof(Pimpl));
    return 0;
}

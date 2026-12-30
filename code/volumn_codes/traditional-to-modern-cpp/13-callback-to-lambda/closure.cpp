#include <array>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>

// Single-threaded probe: count ordinary scalar new calls only during construction.
static bool measuring;
static std::size_t calls;

void* operator new(std::size_t size) {
    if (measuring)
        ++calls;
    if (auto* p = std::malloc(size ? size : 1))
        return p;
    throw std::bad_alloc();
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

void visit(const std::function<void(int)>& cb) {
    cb(3);
    cb(4);
}

template <class F> void measure(const char* name, const F& closure, int& sum) {
    sum = 0;
    calls = 0;
    measuring = true;
    std::function<void(int)> cb(closure);
    measuring = false;
    visit(cb);
    std::printf("%s: closure=%zu wrapper=%zu new=%zu sum=%d\n", name, sizeof closure, sizeof cb,
                calls, sum);
}

int main() {
    void (*plain)(int) = [](int n) { std::printf("plain=%d\n", n); };
    plain(3);
    int sum = 0;
    auto small = [&sum](int n) { sum += n; };
    std::array<int, 256> weights{};
    weights[3] = weights[4] = 1;
    auto large = [&sum, weights](int n) { sum += n * weights[n]; };
    measure("small", small, sum);
    measure("large", large, sum);
#ifdef TO_POINTER
    plain = small;
#endif
}

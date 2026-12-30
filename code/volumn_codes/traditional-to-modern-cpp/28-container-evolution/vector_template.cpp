/* GCC 16.2.1，C++17，运行 sh run.sh。
 * 拷贝中途抛异常后检查旧值、容量和存活数，再重试，退出作用域后核对析构次数。
 * https://timsong-cpp.github.io/cppwp/n4659/allocator.traits.members
 */
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

// 本例只接受拷贝时不修改源对象的类型，包括拷贝抛异常的情形。
template <class T> class Vec {
    static_assert(std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>);
    using Alloc = std::allocator<T>;
    using Traits = std::allocator_traits<Alloc>;

  public:
    Vec() = default;
    Vec(const Vec&) = delete;
    Vec& operator=(const Vec&) = delete;

    ~Vec() {
        while (size_ != 0) {
            Traits::destroy(alloc_, data_ + --size_);
        }
        if (data_) {
            Traits::deallocate(alloc_, data_, cap_);
        }
    }

    void push(const T& elem) {
        if (size_ < cap_) {
            append(elem);
            return;
        }
        const auto limit = Traits::max_size(alloc_);
        if (cap_ > limit / 2 || limit < 4) {
            throw std::length_error("Vec capacity");
        }
        Vec next;
        next.cap_ = cap_ ? cap_ * 2 : 4;
        next.data_ = Traits::allocate(next.alloc_, next.cap_);
        for (std::size_t i = 0; i < size_; ++i) {
            next.append(data_[i]);
        }
        next.append(elem); // elem 也可能是原数组里的一个元素。

        // 到这里才换数组。std::allocator<T> 的实例可以相互释放存储。
        std::swap(data_, next.data_);
        std::swap(size_, next.size_);
        std::swap(cap_, next.cap_);
    }

    T& operator[](std::size_t i) { return data_[i]; }
    const T& operator[](std::size_t i) const { return data_[i]; }
    std::size_t size() const { return size_; }
    std::size_t capacity() const { return cap_; }

  private:
    // 调用方已保证有空位。构造失败的位置不能计入析构范围。
    void append(const T& elem) {
        Traits::construct(alloc_, data_ + size_, elem);
        ++size_;
    }

    Alloc alloc_;
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t cap_ = 0;
};

struct CopyError {};

struct Probe {
    inline static int constructed = 0;
    inline static int destroyed = 0;
    inline static int fail_on = 0;
    const int value;

    explicit Probe(int n) : value(n) { ++constructed; }
    Probe(const Probe& other) : value(other.value) {
        if (fail_on > 0 && --fail_on == 0) {
            throw CopyError{};
        }
        ++constructed;
    }
    ~Probe() { ++destroyed; }
    static int live() { return constructed - destroyed; }
};

static void try_failure(Vec<Probe>& v, int fail_on) {
    const auto old_size = v.size();
    const auto old_cap = v.capacity();
    const auto* old_data = &v[0];
    const int before = Probe::destroyed;
    Probe::fail_on = fail_on;
    try {
        v.push(v[0]);
        assert(false && "expected CopyError");
    } catch (const CopyError&) {
        assert(v.size() == old_size && v.capacity() == old_cap && &v[0] == old_data);
        for (std::size_t i = 0; i < v.size(); ++i) {
            assert(v[i].value == static_cast<int>(i % 4));
        }
        assert(Probe::live() == static_cast<int>(v.size()));
        assert(Probe::destroyed - before == fail_on - 1);
        std::printf("copy #%d failed: size=%zu cap=%zu live=%d cleaned=%d\n", fail_on, v.size(),
                    v.capacity(), Probe::live(), Probe::destroyed - before);
    }
}

static void test_lifetime() {
    Vec<Probe> v;
    for (int i = 0; i < 4; ++i) {
        v.push(Probe(i));
    }
    assert(v.size() == 4 && v.capacity() == 4 && Probe::live() == 4);
    try_failure(v, 3); // 两份旧元素已复制好。
    try_failure(v, 5); // 四份都好了，追加时才失败。
    v.push(v[0]);
    assert(v.size() == 5 && v.capacity() == 8 && Probe::live() == 5);
    std::printf("retry: size=%zu cap=%zu live=%d values:", v.size(), v.capacity(), Probe::live());
    for (std::size_t i = 0; i < v.size(); ++i) {
        assert(v[i].value == static_cast<int>(i % 4));
        std::printf(" %d", v[i].value);
    }
    std::puts("");
    try_failure(v, 1); // 还有空位，不需要扩容。
}

int main() {
    Vec<int> v;
    for (int i = 0; i < 5; ++i) {
        v.push(i);
    }
    assert(v.size() == 5);
    for (std::size_t i = 0; i < v.size(); ++i) {
        assert(v[i] == static_cast<int>(i));
        std::printf("%d%c", v[i], i + 1 == v.size() ? '\n' : ' ');
    }

    Vec<std::string> s;
    s.push("hello");
    s.push(std::string("world"));
    assert(s.size() == 2 && s[0] == "hello" && s[1] == "world");
    std::printf("%s %s\n", s[0].c_str(), s[1].c_str());

    Vec<double> w;
    w.push(1.5);
    int converted = w[0];
    assert(converted == 1);
    std::printf("double to int: %d\n", converted);
#ifdef WRONG_TYPE
    Vec<std::string> t;
    t.push(42);
#endif

    test_lifetime();
    assert(Probe::live() == 0);
    std::printf("constructed=%d destroyed=%d live=%d\n", Probe::constructed, Probe::destroyed,
                Probe::live());
}

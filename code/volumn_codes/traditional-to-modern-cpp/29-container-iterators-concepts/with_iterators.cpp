// 给 Vec<T> 加 begin/end，标准算法就能用;加 concept，接口约束写进类型
#include <algorithm>
#include <concepts>
#include <cstdio>
#include <iterator>
#include <string>

template <class T> class Vec {
  public:
    void push(const T& elem) {
        if (size_ == cap_)
            grow();
        data_[size_++] = elem;
    }
    T& operator[](size_t i) { return data_[i]; }
    const T& operator[](size_t i) const { return data_[i]; }
    size_t size() const { return size_; }

    // 迭代器:就是指针,标准算法要 begin/end
    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }

    ~Vec() { delete[] data_; }
    Vec() = default;
    Vec(const Vec&) = delete;
    Vec& operator=(const Vec&) = delete;

  private:
    void grow() {
        cap_ = cap_ ? cap_ * 2 : 4;
        T* bigger = new T[cap_];
        for (size_t i = 0; i < size_; ++i)
            bigger[i] = std::move(data_[i]);
        delete[] data_;
        data_ = bigger;
    }
    T* data_ = nullptr;
    size_t size_ = 0;
    size_t cap_ = 0;
};

// concept:约束「能 push 的容器」
template <class C, class T>
concept Pushable = requires(C c, const T& v) { c.push(v); };

template <class C, class T>
concept Indexable = requires(C c, size_t i) {
    { c[i] } -> std::convertible_to<T&>;
};

template <Pushable<std::string> C> void fill_with_words(C& c) {
    c.push("alpha");
    c.push("beta");
}

int main() {
    Vec<int> v;
    for (int i = 5; i >= 1; --i)
        v.push(i);
    // 没有迭代器之前:只能手写循环。有了 begin/end,标准算法全能用
    std::sort(v.begin(), v.end());
    auto it = std::find(v.begin(), v.end(), 3);
    int sum = 0;
    std::for_each(v.begin(), v.end(), [&](int x) { sum += x; });
    for (size_t i = 0; i < v.size(); ++i)
        std::printf("%d ", v[i]);
    std::printf("\nfound 3 at index %td, sum=%d\n", it - v.begin(), sum);

    Vec<std::string> s;
    fill_with_words(s); // concept 检查:Vec<string> 能 push(const string&)
    std::printf("%s %s\n", s[0].c_str(), s[1].c_str());

    static_assert(Pushable<Vec<int>, int>);
    static_assert(!Pushable<Vec<int>, std::string>); // Vec<int> 不能 push string
    std::puts("static_asserts passed");
    return 0;
}

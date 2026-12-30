// 没有 begin/end 的容器,标准算法用不了,看报什么错
#include <algorithm>
#include <cstdio>

template <class T> class Vec {
  public:
    void push(const T& elem) {
        if (size_ == cap_)
            grow();
        data_[size_++] = elem;
    }
    T& operator[](size_t i) { return data_[i]; }
    size_t size() const { return size_; }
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

int main() {
    Vec<int> v;
    v.push(3);
    v.push(1);
    v.push(2);
    std::sort(v.begin(), v.end()); // 编不过:Vec 没有 begin
    return 0;
}

// C++20：默认三路比较，concepts 约束模板参数
#include <compare>
#include <cstdio>
#include <string>

class Counter {
  public:
    Counter() = default;
    void increment() { ++count_; }
    int get() const { return count_; }
    auto operator<=>(const Counter&) const = default; // 按成员声明的顺序比较
  private:
    int count_ = 0;
    std::string name_ = "counter";
};

template <typename T>
concept Countable = requires(T t) {
    t.increment();
    t.get();
}; // 约束:能 increment 能 get

template <Countable C> int twice(C& c) {
    c.increment();
    c.increment();
    return c.get();
}

int main() {
    Counter a, b;
    a.increment();
    std::printf("a<b: %d, twice(b)=%d\n", a < b, twice(b));
    return 0;
}

// C++11:std::string 管资源，=default 生成复制，右值引用加移动
#include <cstdio>
#include <string>
#include <utility>

class Counter {
  public:
    Counter() = default;
    Counter(const Counter&) = default;
    Counter& operator=(const Counter&) = default;
    Counter(Counter&&) noexcept = default;
    Counter& operator=(Counter&&) noexcept = default;
    void increment() { ++count_; }
    int get() const { return count_; }

  private:
    int count_ = 0;
    std::string name_ = "counter";
};

int main() {
    Counter c;
    c.increment();
    c.increment();
    std::printf("count=%d\n", c.get());
    return 0;
}

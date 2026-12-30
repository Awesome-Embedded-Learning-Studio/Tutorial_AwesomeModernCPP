// C++98:类、构造函数、成员函数，手动管资源
#include <cstdio>
#include <cstring>

class Counter {
  public:
    Counter() : count_(0), name_(new char[8]) { std::strcpy(name_, "counter"); }
    ~Counter() { delete[] name_; }
    Counter(const Counter& o) : count_(o.count_), name_(new char[std::strlen(o.name_) + 1]) {
        std::strcpy(name_, o.name_);
    }
    Counter& operator=(const Counter& o) {
        if (this != &o) {
            delete[] name_;
            name_ = new char[std::strlen(o.name_) + 1];
            std::strcpy(name_, o.name_);
            count_ = o.count_;
        }
        return *this;
    }
    void increment() { ++count_; }
    int get() const { return count_; }

  private:
    int count_;
    char* name_;
};

int main() {
    Counter c;
    c.increment();
    c.increment();
    std::printf("count=%d\n", c.get());
    return 0;
}

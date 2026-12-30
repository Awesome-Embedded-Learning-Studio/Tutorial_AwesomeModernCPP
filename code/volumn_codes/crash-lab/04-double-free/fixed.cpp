// 04 - Double Free 的修法
//
// 思路只有一条:让释放这件事在一个地方发生一次。

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// 修法一:仍然用裸指针时,释放后立刻置空。delete 一个空指针是什么都不做的。
static void fix_nullptr() {
    int* p = new int(42);
    delete p;
    p = nullptr;
    delete p; // 无操作,不会再有第二次释放
    std::printf("fix 1: second delete on nullptr did nothing\n");
}

// 修法二:所有权交给 unique_ptr,根本不出现手写的 delete。
static void fix_unique_ptr() {
    auto p = std::make_unique<int>(42);
    std::printf("fix 2: unique_ptr owns *p = %d\n", *p);
}

// 修法三:带着资源成员的类,要么禁止拷贝,要么让每个副本各有一份。
class SessionLocked {
  public:
    explicit SessionLocked(const char* n) : name_(new char[std::strlen(n) + 1]) {
        std::strcpy(name_, n);
    }
    SessionLocked(const SessionLocked&) = delete; // 不许拷贝:想要两份就各自建一个
    SessionLocked& operator=(const SessionLocked&) = delete;
    SessionLocked(SessionLocked&&) = default; // 移动可以:整块所有权转手
    SessionLocked& operator=(SessionLocked&&) = default;
    ~SessionLocked() { delete[] name_; }

    const char* name() const { return name_; }

  private:
    char* name_;
};

// 更省事的写法:成员自己管自己的内存,拷贝、移动、析构全都由 string 代劳。
struct SessionSimple {
    std::string name;
};

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    fix_nullptr();
    fix_unique_ptr();

    SessionLocked a("alice");
    std::printf("fix 3: locked session named %s\n", a.name());

    SessionSimple b{"bob"};
    SessionSimple c = b; // 深拷贝,两份各有一块内存,析构时各释放各的
    std::printf("fix 3: simple sessions share nothing: %p vs %p\n",
                static_cast<const void*>(b.name.data()), static_cast<const void*>(c.name.data()));

    std::vector<int> v(4, 7); // 数组成员同理:用 vector 代替 new[]
    std::printf("fix 3: vector of %zu ints is fine to copy\n", v.size());
    return 0;
}

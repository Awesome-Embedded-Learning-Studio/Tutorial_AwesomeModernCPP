---
title: "同一个 Counter，四个年代的写法：从结构体加函数指针到 spaceship 和 concepts"
description: "用四种写法实现 Counter，看看对象地址怎么传，名字占的内存谁来管，C++20 又怎样用默认的三路比较和 concept 简化代码。附四版的编译耗时和可执行文件大小。"
chapter: 17
order: 18
difficulty: intermediate
platform: host
reading_time_minutes: 9
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
  - concepts
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "写了析构就得多写四个：三法则、五法则、零法则"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一个 Counter，四个年代的写法：从结构体加函数指针到 spaceship 和 concepts

这一篇是重读经典 C 系列的第十八案。顺着《C专家编程》里函数指针的话题，笔者写了个计数器 `Counter`，拿纯 C 的写法跟今天的 C++ 做个对照。您看咱们在 C 里写 `c.increment(&c)`，为什么换成成员函数以后，写个 `c.increment()` 就够了？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/18-class-design-evolution/`，`run.sh` 把四个文件挨个编译了一遍，行数、编译时间、产物大小都记了下来。咱们在 Linux x86-64 上用的是 GCC 16.2.1，`c89_style.c` 用的是 `gcc -std=c17`，剩下的三个 `.cpp` 用的是 `g++ -std=c++20`。数字咱们贴在下面：

```text
file            lines compile_ms       size
c89_style.c        20         27      16144
c98_style.cpp      25         62      16640
c11_style.cpp      24        263      24512
c20_style.cpp      24        291      25512
```

咱们只数非空行，四版的行数都在 20 到 25 行之间。`compile_ms` 记的是从调用编译器到链接出可执行文件一共花了多少毫秒，`size` 记的是文件的字节数。每个文件只编了一遍，您再跑的时候，耗时长短的次序也可能变。

您看表里从 62 毫秒涨到 263 毫秒，多出来的时间都花在处理 `<string>` 上了吗？咱们换了头文件，连类的实现也一起换了。光看表里的数字，咱们分不出处理一个头文件花了多久，也看不出可执行文件里多了哪些代码。

## 1979 年的起点和今天的纯 C 模拟

您看 [Bjarne Stroustrup 的回忆](https://www.stroustrup.com/bs_faq.html#invention)，他在 1979 年开始设计后来叫作 C++ 的语言，起初的名字是 C with Classes（带类的 C）。

下面的 `c89_style.c` 是笔者用今天的 C 写的模拟程序。咱们把计数值和两个函数指针放进了同一个结构体：

```c
typedef struct Counter {
    int count;
    void (*increment)(struct Counter*);
    int (*get)(struct Counter*);
} Counter;

void counter_increment(Counter* self) { self->count++; }
int counter_get(Counter* self) { return self->count; }

Counter counter_new(void) {
    Counter c = { 0, counter_increment, counter_get };
    return c;
}

int main(void) {
    Counter c = counter_new();
    c.increment(&c);
    c.increment(&c);
    printf("count=%d\n", c.get(&c));
    return 0;
}
```

咱们把 `c.increment(&c)` 里的两个 `c` 分别看一下。点号左边的 `c` 让咱们取出了结构体里的函数指针，括号里的 `&c` 才是传给 `counter_increment` 的实参。函数拿到这个地址以后，才知道要给哪个对象的 `count` 加一。

您在 C 版的 `main` 里算一下 `sizeof c.increment + sizeof c.get`，咱们在这里量到的是 8 加 8，合起来占了 16 字节。`counter_new` 给两个指针都赋了初值，往后您还可以让它们指向类型相符的别的函数。

## 1998：类、构造函数、三法则

咱们在 C++98 里就能用 `std::string` 了。这里特意让 `c98_style.cpp` 里的 `Counter` 自己管一块字符数组，您看看复制一个对象要做哪些事：

```cpp
class Counter {
public:
    Counter() : count_(0), name_(new char[8]) { std::strcpy(name_, "counter"); }
    ~Counter() { delete[] name_; }
    Counter(const Counter& o) : count_(o.count_), name_(new char[std::strlen(o.name_) + 1]) { std::strcpy(name_, o.name_); }
    Counter& operator=(const Counter& o) {
        if (this != &o) { delete[] name_; name_ = new char[std::strlen(o.name_) + 1]; std::strcpy(name_, o.name_); count_ = o.count_; }
        return *this;
    }
    void increment() { ++count_; }
    int get() const { return count_; }
private:
    int count_;
    char* name_;
};
```

`increment` 和 `get` 换成了成员函数，咱们不用再手动传对象地址，`this` 是编译器自动传的。可要是只复制了 `name_` 里的地址，两个对象析构的时候就会对同一块内存调用两次 `delete[]`。所以咱们还给这个类写了复制构造和复制赋值，让两个对象各管自己的数组。咱们在[讲三法则的那篇](../../ineffective-cpp/objects-and-passing/12-rule-of-five-vs-zero.md)里试过只复制地址的写法。

::: warning 复制赋值时，旧数组释放得太早了
您看配套代码里的 `operator=`，咱们刚执行完 `delete[] name_`，要是接下来的 `new[]` 抛了异常，`name_` 里留的还是已经释放的地址。等对象析构的时候，同一块内存就要释放第二回了。咱们得等新数组分配好了、字符串也拷贝完了，才能释放旧数组并把新地址写进 `name_` 里。
:::

这一版咱们没写比较运算符。哪怕您六种比较都要用，C++98 也没要求咱们手写六个。比如咱们自己定义了 `==` 和 `<`，就可以在用到比较的地方引入 `<utility>` 里 `std::rel_ops` 提供的另外四个运算符。

## 2011：五行 = default 和五法则有什么不同

`c11_style.cpp` 里咱们把 `char*` 换成了 `std::string`：

```cpp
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
```

您数数上面的 `= default`，刚好写了五行。可五法则里算的是析构、复制构造和复制赋值，再加上 C++11 引入的移动构造和移动赋值。咱们写的头一行却是默认构造函数 `Counter()`，后面四行写的才是复制和移动。析构函数咱们没写，编译器会隐式声明一个默认的析构函数。

您再回头看看 C++98 版的复制赋值函数，咱们还得自己安排什么时候释放 `name_` 指向的旧数组。现在 `std::string` 自己管着字符串的存储，`count_` 也有了类内初始值。咱们连上面五行 `= default` 都可以一起省掉。

## 2020：spaceship 和 concepts

到了 `c20_style.cpp`，咱们保留了 `std::string`，又用上了 C++20 的三路比较和 `concept`。spaceship 就是三路比较运算符 `<=>` 的昵称。下面咱们省掉了文件开头的注释和三行 `#include`：

```cpp
class Counter {
public:
    Counter() = default;
    void increment() { ++count_; }
    int get() const { return count_; }
    auto operator<=>(const Counter&) const = default;    // 按成员声明的顺序比较
private:
    int count_ = 0;
    std::string name_ = "counter";
};

template <typename T>
concept Countable = requires(T t) { t.increment(); t.get(); };   // 约束:能 increment 能 get

template <Countable C>
int twice(C& c) { c.increment(); c.increment(); return c.get(); }

int main() {
    Counter a, b;
    a.increment();
    std::printf("a<b: %d, twice(b)=%d\n", a < b, twice(b));
    return 0;
}
```

您看 `main` 里写的是 `a < b`，可咱们在类里只写了 `operator<=>`，怎么就能用 `<` 了？这里的 `a < b` 相当于 `(a <=> b) < 0`。因为咱们写的是 `= default`，编译器就按成员声明的顺序比较，只有 `count_` 相等了才接着比 `name_`。咱们没另外声明 `operator==`，编译器就隐式声明了一个，六种比较表达式都能用了。

咱们只调了一次 `a.increment()`，所以 `a` 的计数是 1。您再看 `std::printf` 里的 `twice(b)`，它连着调了两次 `increment()`，把 `b` 的计数从 0 加到了 2。要是在调用 `twice(b)` 之前就做了比较，比的就是 `1 < 0`，打印的是 `0`。要是等 `twice(b)` 返回了才比，比的就是 `1 < 2`，打印的是 `1`。C++20 没规定实参的求值顺序，咱们用的 `run.sh` 也只编译和链接，不运行生成的程序。

咱们用 `concept` 给 `twice` 的模板参数加了个约束 `Countable`。您看 `requires` 里只检查了 `t.increment()` 和 `t.get()` 能不能调用。要是传进来的对象没有 `increment`，咱们在调用 `twice` 的地方就能看到 GCC 报的 `constraints not satisfied`。

那要是您传的对象两个函数都能调，偏偏 `get()` 返回的是 `std::string` 呢？笔者换了个这样的类型试了一下，`Countable` 的检查通过了。可 `twice` 要返回的是 `int`，咱们没在约束里检查这个转换，编译器到了 `return c.get()` 才报错。

## 四代的代价

```text
示例      用到的写法                        行数    本次耗时    文件大小（字节）
纯 C      结构体加函数指针，手动传 self        20      27 ms     16144
C++98     类、构造析构、三法则                25      62 ms     16640
C++11     std::string、移动语义、=default     24     263 ms     24512
C++20     spaceship、concepts               24     291 ms     25512
```

咱们拿头尾两版对比看看。C 版只数了两次，C++20 版还给计数器起了名字，比较了两个对象。您再看开头的编译命令，三份 C++ 代码用的都是 `-std=c++20`。要是换了标准，同一份代码得编多久？咱们在这里并没有测过。

## 这些差别提醒了什么

读老代码的时候，咱们光看手写的析构和复制赋值，可猜不出作者用的是哪一版标准。您不妨顺着 `name_` 找一找，谁分配的内存，复制完以后又该谁释放？

要换成默认的三路比较，您还得看看原来的比较运算符比了哪些成员。比如咱们只想按次数排个序，两个计数器的次数相同就算打平，那就不能让 `name_` 也跟着参与比较了。

## 参考

- [The Design and Evolution of C++](https://www.stroustrup.com/dne.html) 是 Bjarne Stroustrup 写的 C++ 设计史。
- [C++20 草案的函数调用规则](https://timsong-cpp.github.io/cppwp/n4861/expr.call#8) 说明了实参的求值顺序。
- [简单要求](https://eel.is/c++draft/expr.prim.req.simple) 解释了 `requires` 里怎样检查表达式是否成立。
- [std::rel_ops](https://eel.is/c++draft/depr.relops) 列出了从 `==` 和 `<` 得出另外四种比较的写法。
- [默认比较运算符](https://eel.is/c++draft/class.compare.default) 和[比较表达式的改写规则](https://eel.is/c++draft/over.match.oper) 解释了为什么这里写了 `<=>` 就能用 `<` 和 `==`。
- [constraints and concepts](https://en.cppreference.com/w/cpp/language/constraints) 讲的是 C++20 的 concept，对模板参数的约束。

---
title: "在一块原始内存上构造两次对象：placement new、生存期和 std::launder"
description: "用 placement new 在同一块存储上先后构造两个 Tracer，再对照 std::optional 的 emplace 和 reset。用含 const 成员的 X 说明旧指针何时不能自动指向新对象，以及 std::launder 的前提。"
chapter: 17
order: 24
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
  - 内存管理
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "消毒器都抓不到的那一个:严格别名"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 在一块原始内存上构造两次对象：placement new、生存期和 std::launder

这一篇是重读经典 C 系列的第二十四案。您从内存池或者 `malloc` 拿到了一块内存，大小和对齐都合适了，咱们能直接用里面的 `std::string` 吗？待会儿咱们让构造函数和析构函数各打个招呼，看看同一个地址上都构造过什么对象。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/24-placement-new-lifetime/`，四个文件各有各的点，咱们拿 `run.sh` 把四个文件各编一遍跑一遍。编的时候用的是 GCC 16.2.1，`-std=c++17`。

## 实验一：placement new 和显式析构

咱们从 `d01_placement_new.cpp` 看起：

```cpp
struct Tracer {
    std::string name;
    explicit Tracer(const char* n) : name(n) { std::printf("  construct %s\n", name.c_str()); }
    ~Tracer() { std::printf("  destruct  %s\n", name.c_str()); }
};

int main() {
    alignas(Tracer) unsigned char buffer[sizeof(Tracer)];    // 数组已经存在，还没有 Tracer
    std::puts("before placement new: buffer is raw storage, no Tracer lives here");

    Tracer* t = new (buffer) Tracer("first");                 // 生存期开始
    std::puts("after placement new: a Tracer lives in buffer");

    t->~Tracer();                                             // 生存期结束
    std::puts("after explicit destructor call: buffer is raw storage again");

    Tracer* t2 = new (buffer) Tracer("second");               // 同一块内存，再来一个
    t2->~Tracer();
}
```

咱们跑出来的输出是这样的：

```text
before placement new: buffer is raw storage, no Tracer lives here
  construct first
after placement new: a Tracer lives in buffer
  destruct  first
after explicit destructor call: buffer is raw storage again
  construct second
  destruct  second
```

咱们手里的 `buffer` 是 `unsigned char` 数组，`alignas(Tracer)` 保证它对齐到 `Tracer` 的要求，`sizeof(Tracer)` 保证它的大小够用。不过它只是原始存储，所以还算不上一个 `Tracer` 对象。`new (buffer) Tracer("first")` 用的是 placement new，其实它不分配内存，只在咱们准备好的 `buffer` 上调构造函数，构造函数返回的那一刻 `Tracer` 的生存期开始。`t->~Tracer()` 是显式的析构调用，析构函数开始的那一刻生存期结束，`buffer` 回到了原始存储。咱们在同一块内存上再 `new (buffer) Tracer("second")`，得到的是一个新对象，和第一个已经没有关系了。

普通的 `new` 表达式会为对象申请存储并初始化对象。可这里用的是标准库不分配内存的 placement new，存储归咱们的局部数组管。咱们显式调用析构函数来清理字符串，不能把指向数组里这个对象的指针交给 `delete`。

## 实验二：生存期错误

咱们来看 `d02_lifetime_bug.cpp`：

```cpp
struct Counted {
    int value;
    Counted() : value(42) {}
    ~Counted() { value = -1; }
};

int main() {
    alignas(Counted) unsigned char buffer[sizeof(Counted)];
    Counted* p = reinterpret_cast<Counted*>(buffer);   // 还没有对象，只是指针
    // std::printf("%d\n", p->value);                  // UB:对象还没构造
    new (p) Counted();                                 // 构造
    std::printf("after construct: %d\n", p->value);
    p->~Counted();                                     // 析构，value 被改成 -1
    std::printf("after destruct: %d (reading a dead object is UB)\n", p->value);
}
```

咱们跑出来的是 `after construct: 42` 和 `after destruct: -1 (reading a dead object is UB)`。您看，后一句的输出还特意提醒了咱们，析构后去读 `value` 的行为没有定义（UB）。碰巧读到了析构函数写的 -1，您可不能指望下次还这样。

::: warning 配套程序是故意写错的
咱们把 `buffer` 的地址转成 `Counted*`，原地并没有因此多出一个 `Counted`。构造前那句注释里的成员访问就已经不合法了。配套程序还丢掉了 placement new 返回的指针，光凭地址相同也不能保证原指针就指向了新对象。您改成 `p = new (buffer) Counted()`，后面就能用它访问成员和调用析构了，析构后的读取也得删掉。
:::

咱们这里说的是在构造前和析构后从外面读成员。构造函数和析构函数执行期间有另外的访问规则，所以您能看到析构函数自己还在给 `value` 赋值。

## 实验三：让 std::optional 管理对象的生存期

接着咱们看 `d03_std_optional.cpp`：

```cpp
std::optional<Tracer> opt;                         // opt 已经存在，还没有 Tracer
std::puts("default constructed: no Tracer");
opt.emplace("first");                             // 生存期开始
std::puts("after emplace: Tracer lives in opt");
opt.reset();                                      // 生存期结束
std::puts("after reset: no Tracer");
opt.emplace("second");
opt = std::nullopt;                               // 另一种销毁
```

咱们只摘了 `main` 里切换状态的部分，省去了末尾打印状态的那句。您对照实验一看，提示语变了，可 `construct` 和 `destruct` 仍然各出现了两次。`emplace` 在 `opt` 的存储里构造 `Tracer`，`reset` 销毁了它，而 `opt` 自己却还在。咱们用的是这个接口，不必假定库在里面写了字节数组和布尔标志。

## 实验四：std::launder

咱们来看 `d04_std_launder.cpp`：

```cpp
struct X { const int n; };
int main() {
    X* p = new X{3};                     // p->n 是 const int
    int a = p->n;
    new (p) X{5};                        // 在同一块内存上重新构造，n 变成 5
    // int b = p->n;                     // UB:旧指针 p 指的是旧对象，编译器可能缓存了 3
    int b = std::launder(p)->n;          // launder 告诉编译器「这是个新对象」
    std::printf("a=%d b=%d\n", a, b);
}
```

咱们跑出来是 `a=3 b=5`。这里得对照实验所用标准当时的措辞来读：`new (p) X{5}` 构造了一个新 `X`。原来的 `X` 含有 `const int n`，不满足当时旧指针自动指向新对象的条件。您可以直接用这次构造返回的指针，配套例子用的则是 `std::launder(p)`。

咱们把不调用 `launder` 的版本交给 GCC，开了 `-O2` 也读到了 5。可这个结果并不能证明旧指针的用法合法，也不能说明编译器缓存了 3。咱们依据的是 [C++17 草案的原例](https://timsong-cpp.github.io/cppwp/n4659/ptr.launder)，不同版本对原地替换的条件有调整。

您调 `std::launder` 的时候，新对象得已经在对应地址上开始了生存期，对象的类型还得跟指针指向的类型相似，返回指针能到达的字节也不能超出原来的范围。构造和释放仍得由咱们自己管。配套程序省去了动态存储的释放。您要是只想复现同一地址上构造两次的过程，也可以像实验一那样用对齐的局部数组提供存储，让数组随作用域结束而销毁。

## 一张表

```text
时刻                    本例能否从外部读取成员
placement new 之前      还没有目标对象，不能读
构造函数返回之后        可用构造所得的指针读
显式析构返回之后        不能再访问已销毁对象的成员
重新构造之后            用新指针，旧指针要核对替换条件
```

## 这些差别提醒了什么

咱们读到 `unsigned char buffer[sizeof(T)]` 时，得分清提供存储的数组和随后构造的 `T`。用刚才的 `Tracer` 举例，咱们调 `new (buffer) T` 构造好它，才有了可以访问的 `Tracer`。等到咱们调完 `->~T()`，提供存储的数组还在，可再拿 `reinterpret_cast<T*>(buffer)` 去读原来对象的成员就是 UB 了。

如果咱们只想让一个位置有时存着对象、有时空着，用 `std::optional` 就够了。要在几种类型里挑一种合适的来存，您可以看看 `std::variant`。自己写内存池的时候，咱们还得管存储的对齐，记得用 `new (p) T` 返回的指针去访问新对象，别漏了该调的 `p->~T()`。

## 参考

- [placement new](https://en.cppreference.com/w/cpp/language/new#Placement_new) 介绍了用指定存储构造对象的写法。
- [对象生存期](https://timsong-cpp.github.io/cppwp/n4659/basic.life) 给出了旧指针自动指向新对象的条件。
- [std::launder](https://en.cppreference.com/w/cpp/utility/launder) 列出了对象类型和字节可达范围的要求。

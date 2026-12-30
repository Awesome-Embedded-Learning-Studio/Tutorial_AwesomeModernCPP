---
title: "写了析构就得多写四个：三法则、五法则、零法则"
description: "管着一个裸指针，知道要写析构 delete 它，可没写复制构造和复制赋值。编译器生成的默认版本是浅拷贝，两个对象指向同一块内存，一个析构了另一个就悬垂，再析构就 double free。-Wall 零警告，glibc 到运行时才报 free(): invalid pointer。这是三法则：C++11 起多了移动变成五法则。治本不是把五个写全，是别管裸指针，用 unique_ptr 或者直接存值，零法则。"
chapter: 16
order: 12
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "少了一对中括号:unique_ptr<T> 管住了 new T[n]"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 写了析构就得多写四个：三法则、五法则、零法则

这一篇是 Ineffective C++ 的第十二案，这个系列收的是看着合理却多做了活的实现，前面六篇您在系列首页就能找到。写过析构函数的您可能中过这一招：写了析构，忘了复制。

## 一段看起来很合理的析构

咱们要看的是一段挺常见的代码。写它的人管着一个裸指针，知道 new 了要 delete，于是老老实实写了个析构函数，看上去挺负责的。可他偏偏漏写了复制构造和复制赋值，编译器生成的默认版本做的是浅拷贝，两个对象里的 p 就指向了同一块内存。完整的文件贴在下面，顶上的注释头有 11 行再加一个空行，这里就省掉了：

```cpp
#include <cstdio>
#include <string>

struct Owner {
    std::string* p;
    Owner() : p(new std::string("hello")) {}
    ~Owner() { delete p; }
    // 没写复制构造和复制赋值，默认是浅拷贝
};

int main() {
    Owner a;
    {
        Owner b = a;                                        // 浅拷贝，b.p == a.p
        std::printf("copied, same pointer=%d\n", a.p == b.p);
    }                                                       // b 析构，delete 了 a.p
    std::printf("a.p is now dangling: %p\n", static_cast<void*>(a.p));
    return 0;                                               // a 析构，double free
}
```

配套的代码在 code/volumn_codes/ineffective-cpp/12-rule-of-five-vs-zero/ 里，有咱们写好的 ineffective.cpp、修好了的 fixed.cpp，还有把它们编起来的 CMakeLists.txt。咱们不开 sanitizer（编译时加开关、运行时查内存问题的工具）跑了一遍，终端打出的三行是 `copied, same pointer=1`、`a.p is now dangling: 0x...`，外加 glibc 报的 `free(): invalid pointer`，程序当场就中止了，进程的退出码是 134。可编译器那边倒是一声没吭，-Wall 咱们明明开着，得到的还是零警告，-O0 和 -O2 跑出来的结果也一样（-O0 是不开优化的档位，-O2 是开优化的档位）。

## 默认的复制是浅拷贝

上一节说两个对象指了同一块，咱们就把 `-O0` 生成的汇编翻出来，看看编译器到底做了什么，GCC 16 在整个 .s 文件里根本没有生成复制构造函数的符号，`grep` 也搜不到 `OwnerC1ERKS_` 这样的名字。所以 `Owner b = a` 在 main 里其实就两条指令，相关的两行贴出来给您看。

```text
movq	-40(%rbp), %rax
movq	%rax, -32(%rbp)
```

两条 movq 的中间没有任何 call，所谓拷贝就是把八个字节的指针从 a 的栈位原样搬进 b 的栈位，编译器连复制函数都懒得生成了。麻烦可就出在这里了：等 b 的析构跑起来，它 delete 的正是 a 手里的那块内存，而轮到 a 析构时，咱们就得看着同一块内存再 delete 一次，这样的程序一跑就是未定义行为。

## ASAN 看 use-after-free 的现场

光靠猜是没用的，咱们就直接上 ASAN（AddressSanitizer 的缩写）把现场照出来，给 g++ 加上 `-O0 -g -fsanitize=address` 重新编译了一次，跑起来 ASAN 当场就报出了 `AddressSanitizer: heap-use-after-free`，还说这是一次对 8 个字节的读取，进程的退出码是 1。

报告还给了咱们调用栈，咱们截了要紧的前五帧贴在下面，模板参数用省略号代替了，头文件行号也略掉了。您从上往下读，栈顶那几层全是 `std::string` 的析构链条，而且一层套着一层往里走，标着 `#4` 的那一帧才轮到 `Owner::~Owner()` 本身。

拦在哪一步咱们上一节已经推过了，就是第二次 `delete p` 一进来、string 的析构跑到已释放的内存上去读指针，ASAN 把这一读拦了下来，报告的名字 `heap-use-after-free` 说的正是这一下，真正的第二次 free 还没轮到，程序就停了。报告里 `freed by` 那一段指的是 b 的析构，也就是 main 的第 28 行，`previously allocated` 那一段指的是 `Owner::Owner()`，落在了第 18 行。clang++ 开同样的开关，报的结果也是一样的。

```text
#0  std::__cxx11::basic_string<...>::_M_data()
#1  std::__cxx11::basic_string<...>::_M_is_local()
#2  std::__cxx11::basic_string<...>::_M_dispose()
#3  std::__cxx11::basic_string<...>::~basic_string()
#4  Owner::~Owner() at ineffective.cpp:19
```

不开 sanitizer 的时候，glibc 其实也会报，咱们第一节里看到的那句报错就是它给的，不过它来得晚，重复释放（double free）真的发生了，它才在 free 的时候查出来。要是第二个对象的析构压根就没跑，比如程序直接退了，内存就这么悄悄泄漏掉了，而这时候咱们就什么都拦不住。

标准把写了析构函数还隐式生成复制构造的情形标成了弃用，可 GCC 16.2.1 的实测连显式开 `-Wdeprecated-copy` 也不报，`-Wall` `-Wextra` 咱们一起开着也编了一遍，一个警告也没有给咱们。

## 五法则：写一个就得写五个

修法之一是手写五件套的路子，咱们在 /tmp 里照着试了一版：析构、复制构造、复制赋值、移动构造、移动赋值全由咱们手写，两个复制函数做的是深拷贝，移动的那对做的是所有权转移。同样 `Owner b = a` 的场景，ASAN 开着跑完了也没报错，输出的是 `copied, same pointer=0` 和 `a.p is still alive`，退出码落在了 0。它当然能过，咱们写的五个函数合起来也就 17 行，而零法则版本一行都不用写。

不过下回给类添个成员，您就得记得五个函数一起改，漏改了哪个，再现的就是这一案的 double free。cppreference 的 Rule of three/five/zero 页面也写了同样的要求：要是类需要移动语义的话（移动语义就是把资源从一个对象搬给另一个对象，原对象交出了所有权），比如管着资源的类，写了五个中的任何一个，剩下的四个也得跟着写，五法则说的就是这套要求。它的前身还有个三法则，说的是析构、复制构造、复制赋值三个里咱们手写了哪一个，另外两个咱们也得写，而五法则就是三法则加上移动那一对，名字打 C++11 起就这么叫下来了。同一页还补了一句，缺了移动构造和移动赋值通常不算错误，只是错失了一次优化的机会。

## 零法则：别管裸指针

手写五个的代价已经看见了，零法则的路子就反过来，一个函数都不用咱们写，让类型自己把资源管起来就行了，成员用 `std::unique_ptr` 也就够了，想直接存值的场合就存值。`fixed.cpp` 要紧的部分就这么几行：

```cpp
struct Owner {
    std::unique_ptr<std::string> p = std::make_unique<std::string>("hello");
    // 零法则：什么都不写
};

int main() {
    Owner a;
    // Owner b = a;    // 编不过：unique_ptr 不可复制，编译器拦住了
    Owner b = std::move(a);                                  // 移动是允许的
    std::printf("moved, a.p=%p b.p=%p\n", static_cast<void*>(a.p.get()), static_cast<void*>(b.p.get()));
    return 0;                                               // 各管各的，不 double free
}
```

`std::unique_ptr` 是不可复制的，所以想复制就得显式写，编译器把漏写的路全堵上了，浅拷贝混不进来了。咱们要是把 `Owner b = a` 的注释去掉，编译器立刻就把它拦下来了，咱们看到的错误大意是这样的：

```text
error: use of deleted function 'Owner::Owner(const Owner&)'
note: implicitly deleted because the default definition would be ill-formed
```

咱们顺着 note 往下追，就追到了标准库 `unique_ptr.h` 的第 543 行，那里写的就是：

```cpp
unique_ptr(const unique_ptr&) = delete;
```

想转手所有权的话，您把 `Owner b = a` 换成 `Owner b = std::move(a)`，编译立刻就放行了，打出来的是下面这一行：

```text
moved, a.p=(nil) b.p=0x...
```

咱们又开着 ASAN 跑了一回，它也是干净的。

要是您想要可复制的值语义，那就别包指针了，直接存 `std::string` 就好了，它自带的复制本来就是深拷贝，一行都不用您写。

## 参考

- [Rule of three/five/zero - cppreference.com](https://en.cppreference.com/w/cpp/language/rule_of_three)：三法则、五法则、零法则三者的关系在这页讲得全，咱们引五法则说法的时候翻的就是它，您要对照也从这个入口进。
- [Copy constructor - cppreference.com](https://en.cppreference.com/w/cpp/language/copy_constructor)：复制构造的生成与删除条件这页列了，咱们查删除条件的时候靠的就是它，`Owner` 的复制构造被编译器删掉，正对应这里的情形。
- [std::unique_ptr - cppreference.com](https://en.cppreference.com/w/cpp/memory/unique_ptr)：`std::unique_ptr` 的独占所有权语义这页讲了，不可复制、可移动的特性您都能在这页查到。

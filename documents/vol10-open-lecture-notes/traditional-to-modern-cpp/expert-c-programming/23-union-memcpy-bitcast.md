---
title: "把 float 的位读出来：联合体、memcpy、bit_cast 和指针强转，四条路各自的 condition"
description: "对照 C 联合体、memcpy、C++20 的 std::bit_cast 和指针强转。bit_cast 要求两种类型可平凡复制且大小相同。解引用强转后的指针访问 float 是未定义行为，对比脚本中的 UBSan 结果和另开 -O2 后的 GCC 警告。"
chapter: 17
order: 23
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "消毒器都抓不到的那一个:严格别名"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把 float 的位读出来：联合体、memcpy、bit_cast 和指针强转，四条路各自的 condition

这一篇是重读经典 C 系列的第二十三案。咱们要看一个 `float` 在内存里存的是什么，把它的位按 `unsigned int` 来读，这就是常说的类型双关（type punning）。您在老 C 程序里见过的联合体写法，换成 C++ 还能用吗？咱们把四条路各写一遍。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/23-union-memcpy-bitcast/`，咱们在四个文件里各写了一种做法。`run.sh` 用的编译器是 GCC 16.2.1，C 用的是 `-std=c17`，C++ 用的是 `-std=c++17`，而 `bit_cast` 用的是 `-std=c++20`。四个程序读的都是 `1.0f`，这次都打印了 `0x3f800000`。下面咱们只摘各自的程序输出和分组标题，额外的检查留到指针强转的部分再讲。

```text
=== union (C) ===
float 1.0f bits = 0x3f800000

=== memcpy (C++) ===
float 1.0f bits = 0x3f800000

=== bit_cast (C++20) ===
float 1.0f bits = 0x3f800000
static_assert passed: bit_cast works at compile time

=== pointer cast (UB) ===
float 1.0f bits = 0x3f800000 (UB, may be wrong)
```

结果一样，咱们就能把四个写法互换着用吗？咱们得看程序用的是什么语言，再看它究竟读了哪个对象。

## 联合体：C 认，C++ 不认

咱们看 `union_read.c`：

```c
union FloatBits {
    float f;
    unsigned int u;
};

int main(void) {
    union FloatBits fb;
    fb.f = 1.0f;
    printf("float 1.0f bits = 0x%x\n", fb.u);
}
```

咱们写 `f` 读 `u`，读到的是同一段存储按 `unsigned int` 解释的结果。C11 草案的 6.5.2.3 节脚注 95 还提醒了一句，换个类型解释也可能遇到所谓的陷阱表示，也就是不能当成该类型正常值来读的位组合。这里咱们用的无符号整数没有这个问题，具体的位模式仍跟浮点表示有关。

咱们把同一段代码按标准 C++ 来看，给 `f` 赋值后有效的成员是 `f`，所以再读 `u` 就是未定义行为。GCC 的文档给出了通过联合体本身访问的扩展支持，咱们也不能把这个扩展当作标准 C++ 的保证。

## memcpy：两边都认

咱们看 `memcpy_read.cpp`：

```cpp
float f = 1.0f;
unsigned int u;
std::memcpy(&u, &f, sizeof u);
```

咱们调的 `memcpy` 按字节拷贝。这里两个对象的大小相同，咱们把 `f` 的字节拷进了 `u`，再按 `u` 自己的类型读。C 和 C++ 都允许咱们这么做。您用 `-O2` 编译这个例子再看汇编，GCC 已经把算好的常量直接传给了 `printf`，省去了对 `memcpy` 的调用。

不过优化器算出了这个数，咱们就能拿它做 `constexpr` 变量的初值吗？C++20 之前不行，到了 C++20 也不能在常量表达式里调 `memcpy`。

## bit_cast：C++20 的编译期答案

编译期的写法咱们看 `bitcast_read.cpp`：

```cpp
auto u = std::bit_cast<unsigned int>(f);
constexpr float cf = 1.0f;
constexpr auto cu = std::bit_cast<unsigned int>(cf);
static_assert(cu == 0x3f800000);
```

咱们核对 `std::bit_cast` 的 C++20 要求：源类型和目标类型的大小相同，两边还得都是可以平凡复制的类型。`float` 和 `unsigned int` 的大小都是 4 字节，对齐的要求也碰巧都是 4 字节。您看配套源码开头的注释时留意一下，对齐相同并非标准的要求。

咱们在 C++20 里写下 `constexpr auto cu = std::bit_cast<unsigned int>(cf)`，编译器算出了 `0x3f800000`，后面的 `static_assert` 也就通过了。

## 指针强转：错的那条

写错的版本在 `wrong_pointer_read.cpp` 里，咱们过一遍：

```cpp
float f = 1.0f;
unsigned int u = *reinterpret_cast<unsigned int*>(&f);
```

咱们顺着 `*` 往里看，指针转过了，原地放着的还是一个 `float`。严格别名规则限制了程序能通过哪些类型的表达式访问同一个对象。这里咱们通过 `unsigned int*` 去读浮点对象的值，违反了这个限制，所以在 C 和 C++ 里都是未定义行为。您还可以对照[严格别名违规时优化器怎样处理读取](../../../crash-lab/f-after-optimization/22-strict-aliasing.md)。

咱们跑了 UBSan（未定义行为检查器），没有收到严格别名的报告。脚本在普通编译时还统计了警告数，用的是没开优化的选项。您在配套目录里另跑 `g++ -O2 -Wstrict-aliasing=2 -S wrong_pointer_read.cpp -o -`，倒是能看到 `dereferencing type-punned pointer will break strict-aliasing rules`。咱们看的是编译时的警告，它没法预言运行时具体会读到什么。

## 一张表

```text
写法              C            C++          编译期    条件
联合体            按对象表示重读  本例是 UB   不能      留意目标类型的陷阱表示
memcpy            可以          可以        不能      C++20 里仍不能用于常量求值
bit_cast          没有          可以        本例能    C++20，等大小、两边都可平凡复制
强转后解引用      UB            UB          不能      以本例的整数类型访问浮点对象
```

您要是把旧的 C++ 代码迁到 C++20，原来用的 `memcpy` 仍然能用。咱们这里换成 `bit_cast`，是为了让编译器在 C++20 的常量表达式里也能检查结果。

## 这些差别提醒了什么

咱们读老代码时可以看看联合体里最后写入的成员，再看编译这个文件用的语言模式。要是您看到的是指针强转，还得顺着看程序有没有通过它按不允许的类型访问对象。

咱们用 C++20 写这个例子，就可以直接用库里的 `bit_cast`。C++20 之前用 `memcpy` 也能读出同样的位模式。您要让同一段代码给 C 和 C++ 共用，可以用两边都有的 `memcpy`，同时检查源和目标的大小。

## 参考

- [std::bit_cast 的约束](https://eel.is/c++draft/bit.cast) 是大小相同和两边都可平凡复制。
- [C 的联合体成员读取](https://en.cppreference.com/w/c/language/union) 可与 C11 的 6.5.2.3 节对照。
- [GCC 的别名优化选项](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html#index-fstrict-aliasing) 区分了通过联合体读成员和通过指针读对象。
- [GCC 的别名警告](https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html#index-Wstrict-aliasing) 说明了警告的适用条件。

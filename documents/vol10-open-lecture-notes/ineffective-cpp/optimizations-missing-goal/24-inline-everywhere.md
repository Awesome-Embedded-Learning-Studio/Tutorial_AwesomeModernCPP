---
title: "到处加 inline，编译时间翻了一倍：头文件里的函数体每个 TU 都要编一遍"
description: "200 个函数全带 inline 写在头文件里，50 个调用点文件各 include 它，每个 TU 都要把这 200 个函数体编译一遍，编译时间 1.54 秒对 0.72 秒，慢一倍。改一个函数的实现，50 个调用点 TU 全要重编，不 inline 的版本只重编一个 funcs.cpp。产物反而更小，因为函数全内联进调用点了。inline 是给优化器的提示，不是编译期的强制指令，-O2 下编译器自己会判断该不该内联。-Wall 不报，这是合法代码只是拖编译。"
chapter: 16
order: 24
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一千个连接，每个缓冲区都开到 1 MB：省下的几次扩容换不回 1 GB 的常驻内存"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 到处加 inline，编译时间翻了一倍：头文件里的函数体每个 TU 都要编一遍

这一篇是 Ineffective C++ 的第二十四案，排在没有达到预期的优化组的第二篇。听说 `inline` 能省函数调用的开销，咱们写函数的时候顺手都加上，这是很多人学 C++ 时养成的习惯。

## 一段看起来很合理的 inline

咱们要看的代码在 `code/volumn_codes/ineffective-cpp/24-inline-everywhere/`，下面分了两个子目录 `inline/` 和 `noinline/`，各放了 200 个函数和 50 个调用点文件，`inline/` 下的 `.cpp` 是 51 个，而 `noinline/` 多一个 `funcs.cpp`，所以是 52 个。编译的时候每个 `.cpp` 各算一个翻译单元（TU，一个 `.cpp` 文件加上它 `include` 的头文件）。`inline/funcs.h` 开头是这样的（注释头 2 行省了，后面到 `f199` 的函数都是同款）：

```cpp
#pragma once

inline int f0(int x) { return x * 3 + 1; }
inline int f1(int x) { return f0(x) + 1; }
inline int f2(int x) { return f1(x) + 2; }
// ... 一直到 f199
```

咱们再看 `noinline/funcs.h`，它只放了声明（开头那行注释同样省了）：

```cpp
#pragma once

int f0(int x);
int f1(int x);
// ... 一直到 f199
```

咱们把函数体放在 `noinline/funcs.cpp` 里。两边的 50 个调用点文件 `call_0.cpp` 到 `call_49.cpp` 长得一样，写的是 `#include "funcs.h"` 然后第 i 个调一次 `f199(i)`：

```cpp
#include "funcs.h"
int g0() { return f199(0); }
```

咱们用 g++ 开 `-O2` 编了跑三遍，头一遍的时间是下面两行（`time` 的 real）：

```text
inline 版    1.542 s   可执行文件 19160 字节
noinline 版  0.717 s   可执行文件 33880 字节
```

`inline` 版编译慢了一倍多（三遍是 1.542、1.542、1.511 秒对 0.717、0.718、0.712 秒），可执行文件反而小了四成多。`-Wall -Wextra` 咱们编译时都开着，等到的警告一个都没有。

## 慢在哪：每个 TU 都编一遍

cppreference 对 `inline` 的说明，原文咱们贴在下面：

```text
(since C++17) The original intent of the inline keyword was to serve as an indicator to the optimizer that inline substitution of a function is preferred over function call…
```

它原本的用意是给优化器的提示，算不上一条编译期的强制指令。可 `inline` 还有一个咱们容易忘掉的语义，它允许函数在多个翻译单元里有相同的定义。TU 是什么咱们前面说过了，这儿说它为什么慢：每个 TU 都单独地编译成一个 `.o`。

咱们看 `inline/` 里的 50 个调用点 TU，每个都 `include` 了 `"funcs.h"`，都要把那 200 个函数体从头到尾地解析、生成中间代码、走一遍优化，哪怕这个 TU 最后只调了 `f199`。200 个函数乘 50 个 TU 得到的是一万次函数体编译。`main.cpp` 咱们还没算在里头，它没 include 头文件、只声明了 `g0` 到 `g49`。`noinline/` 里只有 `funcs.cpp` 一个 TU 编译了这 200 个函数体，其他 50 个调用点 TU 只看到了一行声明，编译调用的时候留一个符号引用就行。

咱们改了调用点数量验证这个关系，这一组是另跑的一轮：

```text
调用点数    inline 版    noinline 版
   10       0.32 s       0.29 s
   50       1.45 s       0.71 s
  200       5.74 s       2.34 s
```

表里的数摆在这儿，`inline` 版的编译时间随调用点数线性涨，`noinline` 版倒是长得慢得多，多出来的那一点是咱们编译更多调用点和链接更多 `.o` 的时间。

## 产物为什么反而小

`inline` 版的可执行文件是 19160 字节，`noinline` 版的是 33880 字节，差了四成多，`size` 看到的代码段是 3979 对 12781 字节。咱们用 `nm -C` 数了一下 `f0` 到 `f199` 的符号，`inline` 版的可执行文件里一个都没有，`noinline` 版倒是正好 200 个。原因是 `-O2` 下编译器把这 200 层加法全内联进了调用点，`f199(0)` 变成了常量 `19901`，连函数都不用生成了。`noinline` 版的函数体在 `funcs.cpp` 里，编译 `call_i.cpp` 的时候看不到函数体，只能留一个真正的函数调用，链接的时候才接上，200 个函数体就都留在可执行文件里了。

这是 `inline` 带来的收益：跨 TU 内联，函数体跟着头文件进了别的 TU，那边的编译器才有机会把它折进调用点。可这个收益只在函数真的很小、调用点真的该内联的时候才成立。`-O2` 下编译器对同一个 TU 里的函数调用本来就会自动内联，不需要咱们写 `inline`。`inline` 做的是让定义对其他 TU 可见，函数要不要内联它倒是管不着。

## 改一个函数的实现

更疼的是改一行代码的代价。咱们用 `make` 做依赖跟踪，全编一遍留下了 `.o`，然后改 `f0` 的返回值再编一遍。这是 make 的数：

```text
             全编        改 f0 实现后重编
inline 版    1.48 s      1.54 s（51 个 TU 全重编）
noinline 版  0.76 s      0.19 s（只重编 funcs.cpp 再链接）
```

`inline/` 里 `f0` 的函数体在 `funcs.h` 里，改它就是改头文件了，50 个调用点 TU 都 include 了它，`make` 的规则把 `main.o` 也挂在 `funcs.h` 上。咱们的 Makefile 是实验时手写的，咱们没把它放进配套目录，配套里放的是 `CMakeLists.txt`。咱们当时写得图省事，把每个 `.o` 都挂给了 `funcs.h`，而没按 include 关系写依赖，所以 51 个 `.o` 全重编，改一行等于把整个项目重编了一遍。`noinline/` 里 `f0` 的函数体在 `funcs.cpp` 里，改它只动了 `funcs.cpp` 自己，重编它一个再链接就行了，50 个调用点的 `.o` 原样能用。项目越大的时候，这个差别对咱们就越疼，几百个 TU 的项目改一行实现要等几分钟编译，就是这么来的。

咱们以为 touch 头文件只有 inline 版全重编，结果两边都全重编。要是只 `touch funcs.h` 而不改内容，因为 `noinline/` 的调用点也 `include "funcs.h"`，再加上 `make` 的规则把每个 `.o` 都挂在 `funcs.h` 上，所以两边的所有 `.o` 都重编了。差别只在改的是什么：改声明两边都得全体重编，改实现的话只有 `inline` 版要重编。

## 运行时间呢

咱们写了个变体循环调用 `g0()` 一百万次，两边咱们各编了一份，没有一份进了配套目录，两边的运行时间都是 1 到 2 毫秒，其实没有差别。反汇编看了一下两边被 `-O2` 折叠的方式不同：`inline` 版的调用点看得见 200 层函数体，循环里每轮调的还是 `g0()`，可 `g0` 内部那 200 层调用链没了，`g0` 直接折成了 `mov $19901, %eax` 加 `ret`。`noinline` 版的调用点看不见函数体，`g0` 保留了一个尾调用，也就是直接跳进 `f199`、跳过去不再回来的调用，不过 `f199` 在 `funcs.cpp` 里被整体内联成一条 `lea` 指令（算 3x+19901）加 `ret`。到了运行时两边每轮都是一次 `call` 加两三条指令，`inline` 在这个案子里没换来任何运行时的收益，只换来了编译时间翻倍。

## 换个编译器也一样

咱们用 clang++ 也编了一遍，`inline` 版用了 1.165 秒，`noinline` 版用了 0.711 秒，方向和 g++ 是一致的。clang 这一遍开的也是 `-O2`，和 g++ 是同一档的。函数体在每个 TU 的编译里都要解析一遍，这是编译器前端的工作，这跟编译器是谁其实没关系。

## 原来的写法什么时候还能用

`inline` 真正该用的地方，是函数定义必须放在头文件里的时候。类内定义的成员函数、模板都是这一类。这些函数的定义在头文件里是因为不放那儿没法用，`inline` 是让它们能在多个 TU 里重复定义的手段。能用 `.cpp` 的函数就放 `.cpp`，内联的事让编译器自己决定。咱们真的想跨 TU 内联一个大热点函数，现在的办法是链接期优化（LTO 即 `-flto`），不用靠 `inline` 关键字硬塞了。

## 参考

- [inline specifier](https://en.cppreference.com/w/cpp/language/inline) 讲的是 `inline` 的两层语义：给优化器的提示，和允许多 TU 重复定义，咱们这一案的两半都是从这儿来的。

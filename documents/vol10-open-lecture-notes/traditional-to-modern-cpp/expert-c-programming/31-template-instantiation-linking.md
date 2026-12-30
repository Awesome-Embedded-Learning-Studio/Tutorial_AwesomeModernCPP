---
title: "两个 .cpp 都用了同一个模板，链接后剩几份：弱符号和 extern template"
description: "tu1.cpp 和 tu2.cpp 都调用了 Pair<int>::sum。对照目标文件里的弱符号和链接后的定义，再看加了显式实例化声明后 tu2 的目标文件如何引用这个函数。"
chapter: 17
order: 31
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 模板
  - 工具链
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "把 C 和 C++ 编成 .o：三个符号和六个符号是怎么数的"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 两个 .cpp 都用了同一个模板，链接后剩几份：弱符号和 extern template

这一篇是重读经典 C 系列的第三十一案。您把模板写在头文件里，几个 `.cpp` 都用到了同一个成员函数，最后程序里有几份它的机器码？咱们从各自编出来的目标文件查到链接后的可执行文件。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/31-template-instantiation-linking/`。咱们用 GCC 16.2.1 跑 `compare.sh`。`pair.h` 里放的是模板，`tu1.cpp` 和 `tu2.cpp` 各用了一次整数版本。这里选了 `-O0`，因为开 `-O2` 后咱们在求和的调用处已经能直接看到算好的常量了。下面的符号表摘自 `nm -C`，咱们简写了分组标题和文件名。

## 模板

咱们要用的模板在 `pair.h` 里：

```cpp
template <class T>
struct Pair {
    T a, b;
    T sum() const { return a + b; }
};
```

咱们来看看 `tu1.cpp` 和 `tu2.cpp` 的内容：

```cpp
// tu1.cpp
#include "pair.h"
int use_pair_int() { Pair<int> p{1, 2}; return p.sum(); }

// tu2.cpp
#include "pair.h"
int use_pair_int2() { Pair<int> p{3, 4}; return p.sum(); }
int use_pair_double() { Pair<double> p{1.5, 2.5}; return static_cast<int>(p.sum()); }
```

咱们看用法，`tu1` 用了 `Pair<int>`，`tu2` 用了 `Pair<int>` 和 `Pair<double>`。

## 链接前：两份

```text
=== tu1.o ===
0000000000000000 W Pair<int>::sum() const

=== tu2.o ===
0000000000000000 W Pair<double>::sum() const
0000000000000000 W Pair<int>::sum() const
```

咱们在 `tu1.o` 和 `tu2.o` 里各看到一份 `Pair<int>::sum` 的定义。这里的 `W` 标的是弱符号，链接时允许出现多个同名的弱定义。您从这个字母看不出函数体的机器码是否相同，也还不知道哪些代码会留在最后的程序里。

咱们看两个 `.o` 的大小：`tu1.o` 1768 字节，而 `tu2.o` 有 2480 字节。您可别把文件大小的差值全算给 `Pair<double>::sum`，因为 `tu2` 里还多写了一个调用它的函数。

每个源文件连同它包含的头文件，经过预处理以后就构成了一个翻译单元。这里咱们没写显式实例化的指令，编译器根据各自的调用实例化了所需的成员函数，咱们管这个过程叫隐式实例化。只包含头文件可不一定会生成函数的机器码。

## 链接后：一份

```text
=== 可执行文件 ===
000000000000125c W Pair<double>::sum() const
00000000000011a4 W Pair<int>::sum() const
```

咱们把 `tu1.o` 和 `tu2.o` 链接到一起，再看可执行文件里的定义，`Pair<int>::sum` 只剩一份了。而 `Pair<double>::sum` 本来就只在 `tu2.o` 里有定义，链接以后仍然只有一份了。

要知道代码怎么合并的，您可以在配套目录里跑 `g++ -c tu?.cpp`，再用 `readelf --section-groups tu?.o` 查两个目标文件的节区组。咱们在两个目标文件里能看到签名相同的 COMDAT 组，也就是链接器可以按组签名去重的节区。所以链接器不需要逐字节比较函数体。

您可别拿链接成功来判断定义是否一致。C++ 的单一定义规则（ODR）要求这里的模板定义使用相同的记号序列，相关名字的查找结果也得符合要求。要是咱们让 `tu1.cpp` 用 `a + b`，却在 `tu2.cpp` 里改成了 `a - b`，程序就违反了规则，编译器和链接器都不一定给您报错。

## extern template：在 tu2 里只留下引用

C++11 引入了显式实例化声明。咱们在这里用 `extern template` 声明整数版的实例化由别处提供，再看看编译器给这个翻译单元生成了什么：

```cpp
// tu2.cpp 加一行
#include "pair.h"
extern template struct Pair<int>;
int use_pair_int2() { Pair<int> p{3, 4}; return p.sum(); }
int use_pair_double() { Pair<double> p{1.5, 2.5}; return static_cast<int>(p.sum()); }
```

脚本实际编译的是 `tu2.cpp` 的临时变体。它查了整数版本的符号，接着又查了所有 `Pair` 符号。咱们按类型各摘一行，重复出现的整数版本只列一次：

```text
                 U Pair<int>::sum() const
0000000000000000 W Pair<double>::sum() const
```

咱们看到 `Pair<int>::sum` 从 `W` 变成了 `U`（未定义引用），`tu2.o` 里只留下了对这个函数的引用。而 `Pair<double>::sum` 没有 `extern template`，所以还是 `W`。

咱们看清楚这里的区别：脚本最后只编译了变体并查符号，并没有再链接改过的文件。`tu2.o` 在这里代指变体的目标文件。要写一个完整的程序，咱们还得在别处给出显式实例化定义，不能只靠 `tu1.o` 里碰巧有同名的弱定义。

## extern template 的用处

如果您怀疑某个模板拖慢了编译，可以量量各个翻译单元的编译时间，再看有多少地方重复生成了同一个函数。咱们这里只量了文件大小，没测省下了多少时间。

咱们可以在一个 `.cpp` 里包含模板定义并写 `template struct Pair<int>;`，在其他使用它的 `.cpp` 里写 `extern template struct Pair<int>;`。像 `sum` 这样定义在类里的内联函数，编译器仍然可以为了内联而实例化它的函数体。

## 一张表

```text
                 隐式实例化          extern template
调用方目标文件    本例各有独立定义    本例的使用方只留下引用
符号类型          W（弱定义）        U（未定义引用）
提供定义          按需隐式实例化      另一个翻译单元显式实例化
编译时间          未测               未测
ODR 要求          定义须一致          定义仍须一致
```

## 这些差别提醒了什么

咱们看 `nm` 输出，`W` 标出的是弱定义，`U` 只说明这里引用的符号还得由别处提供。您不能单凭 `U` 倒推出源码里一定写了 `extern template`。

您要是决定集中提供某个模板的实例化，别忘了把提供定义的目标文件也加进链接。咱们还得保证各处看到的是一致的模板定义。

## 参考

- [class template instantiation](https://en.cppreference.com/w/cpp/language/class_template#Class_template_instantiation) 讲的是隐式实例化和显式实例化，`extern template` 在显式实例化声明那段。
- [显式实例化的定义与声明](https://eel.is/c++draft/temp.explicit) 说明了内联函数的例外和提供定义的要求。
- [单一定义规则](https://en.cppreference.com/w/cpp/language/definition) 解释了多个翻译单元里的定义须满足什么条件。
- [Itanium C++ ABI 的重复定义处理](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#vague) 介绍了 COMDAT 组的用途。

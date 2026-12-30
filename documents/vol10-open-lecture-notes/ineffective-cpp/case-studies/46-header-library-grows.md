---
title: "头文件库从 1 个功能增到 20 个，只用一个功能的程序要多编多久？"
description: "用户程序只调用 Feature0。库从 1 个功能增到 20 个，一次构建从 47 毫秒增到 60 毫秒。另两版引入不同的标准头，用时分别为 432 和 610 毫秒。空程序用时 45 毫秒。这些用时的差值里有多少能归给解析？"
chapter: 16
order: 46
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
  - 模板
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "改一个公共头里的函数，为什么要重编 21 个源文件？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 头文件库从 1 个功能增到 20 个，只用一个功能的程序要多编多久？

咱们手里有一份只用一个功能的小程序。假如您升级了头文件库，自己的调用一行都没改，编译时还要读进来多少新代码？

## 一段看起来很合理的头文件库

您可以在仓库里找到配套的实验目录：

```text
code/volumn_codes/ineffective-cpp/46-header-library-grows/
```

咱们比较的 `v1/`、`v2/` 和 `v3/` 分别有 1 个、5 个和 20 个功能。您可以从 `header_lib.h` 里找出相邻的两个功能，下面摘的是 `v2/` 里的写法，省去了 `#pragma once` 后面的两行注释和大部分辅助函数。注释里的 100 个是每组的总数，开头那组咱们已经列出了其中一个：

```cpp
#pragma once

// ---- feature_0 ----
template <class T> struct Feature0 {
    static T apply(T x) { return x * 1 + 0; }
};
template <class T> inline T feature0_helper0(T x) { return x + 0; }
// ... 100 个 helper
// ---- feature_1 ----
template <class T> struct Feature1 {
    static T apply(T x) { return x * 2 + 1; }
};
// ... 100 个 helper
// ---- feature_2 ----
// ...
```

您继续翻下去，每个功能都定义了一个模板类和 100 个 `inline` 辅助函数模板。咱们把定义都放在了头文件里，三个版本共用的调用代码只有下面两行：

```cpp
#include "header_lib.h"
int main() { return static_cast<int>(Feature0<int>::apply(1)); }
```

咱们用 g++ 的 `-O2` 优化档编译了三个版本：

```text
v1 (1 个功能):    47 ms    15784 字节
v2 (5 个功能):    48 ms    15784 字节
v3 (20 个功能):   60 ms    15784 字节
```

咱们没有改过 `user.cpp` 里的调用，它用的始终是 `Feature0`。您把表中头尾两行一对，可执行文件的大小没变，这次编译却从 47 毫秒增加到了 60 毫秒。咱们用 `-Wall -Wextra` 编译时没有收到警告。

## 如果库里还包含了标准头

咱们每增加一个功能就多写了 100 个辅助函数模板，加到 20 个功能时就有了 2000 个。您从上表能算出两次构建差了 13 毫秒，光看用时还不知道其中有多少花在了解析上。

咱们再换两份头文件试试。下表数的是各版 `header_lib.h` 直接包含的标准头。您可以打开 `v3heavy/` 里的头文件，找找 `<iostream>` 和 `<regex>` 的包含指令。这回只保留了功能类，没有附带前面的辅助函数模板：

```text
v1heavy (1 个功能,带 4 个标准头):   432 ms
v3heavy (20 个功能,带 8 个标准头):  610 ms
```

您还可以拿空的 `main` 做对照。咱们编译空程序用了 45 毫秒，单独加上 `#include <iostream>` 以后用了 194 毫秒。多出的时间约为 150 毫秒。

咱们从空程序的 45 毫秒换到 `v3heavy` 的 610 毫秒，两次相差了 565 毫秒。您看这回既加了标准头，也换了程序的内容，所以不能只把差值算给某一个头文件。

## 追踪编译时间去哪了

您要是想查 `iostream` 在库里的影响，该拿哪两组用时相减？用空程序的 45 毫秒当基线，咱们从 194 毫秒里减出去，测到的是单独加头的变化。您不能把这段差值直接从 610 毫秒里扣掉，因为库中别的头也可能间接包含相同的声明。咱们得保留其余源码，只改要检查的包含指令。

您给 g++ 加上 `-H`，就能顺着缩进读出头文件的包含层级。咱们从 `v3heavy/header_lib.h` 往下查，看看它直接包含了哪些标准头。要看编译器各个阶段花了多少时间，还可以用 `-ftime-report` 查各阶段的耗时。

## 为什么没用也要解析

咱们回到 `v3`，在 `user.cpp` 里写了 `#include`，预处理器就把 `header_lib.h` 里的 2000 个辅助函数模板也放进了这个翻译单元。翻译单元指的是预处理以后交给编译器的源码。您就算没用 `Feature19`，这批共 2000 个定义也得按模板的语法解析。

您再打开 `v3heavy` 里的 `header_lib.h`，20 个功能的版本在开头包含了 8 个不同的标准头。咱们只调了 `Feature0`，可 `<regex>` 也已经包含进来了。咱们是不是能说 `Feature7` 离不开它，或者 `Feature15` 必须用 `<filesystem>` 呢？您读对应的类定义就能核对，里面只写了算术运算。

## 修法：拆头

如果咱们给每个功能单独写一个头文件，您就可以只包含调用处需要的定义。下面是假设某个功能需要正则表达式时的组织办法：

```cpp
// feature0.h
#pragma once
template <class T> struct Feature0 {
    static T apply(T x) { return x * 1 + 0; }
};

// feature7.h
#pragma once
#include <regex>                 // 只有这个功能要 regex
// ...

// user.cpp
#include "feature0.h"            // 只 include 用到的
int main() { return static_cast<int>(Feature0<int>::apply(1)); }
```

您可以拿 47 毫秒的单功能版本作参照。要是咱们把 20 个功能分别放进不同的头文件，用户只包含自己用到的头，给其他功能添代码就不必改动这个头了。实际的节省还得单独量。

您用 `std::string` 时可以直接包含 `<string>`，用正则表达式时再加上对应的 `<regex>`。咱们用 Boost 的字符串裁剪功能时，也可以直接包含对应的 `boost/algorithm/string/trim.hpp`。

## 真要一个头呢

如果您希望调用方也能一次引入整个库，可以另给一个包含所有子头的 `library_all.h`。咱们前面算出的 13 毫秒来自单功能版和多功能版的比较，而 565 毫秒是空程序与 `v3heavy` 的差值。两回都没测过这个总头文件的开销。给只要一个功能的读者写示例时，咱们就把 `#include "library/feature0.h"` 写在调用旁边。

> 如果您想试 C++20 的模块，咱们可以设想只导入 `library.feature0` 这个模块。模块接口的编译结果能不能复用，还得看构建工具处理依赖的方式。咱们这里没有测模块。

## 关掉优化还会读入那些辅助函数吗

咱们用 `-O0` 关掉优化，再和 `-O2` 下的 `v3/user.cpp` 预处理结果比较，两份结果里都有完整的 2000 个辅助函数模板。您也可以在配套目录里试试，加上 `-E` 就能看到预处理后的源码。

不过您换到 `v3heavy` 看 `-H` 的输出，标准头间接包含的文件还可能随选项变化。咱们在两档下写的是同一组包含指令，不能据此认定完整的头文件清单也相同。

## 原来的写法什么时候还能用

您可以从调用处反查依赖。如果您总是一起用其中几个功能，咱们放在同一个小头文件里也方便。可要是用到正则表达式的只有一个功能，您就得检查其他调用方会不会通过共用的头文件间接包含 `<regex>`。

## 参考

- [GCC 的预处理选项](https://gcc.gnu.org/onlinedocs/gcc/Preprocessor-Options.html)，您可以查 `-H` 输出的缩进表示什么。

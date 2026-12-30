---
title: "C 库编出 math_add，C++ 找 _Z8math_addii：extern C 解决的是符号名对不上"
description: "C 库定义 math_add 和 g_calls。C++ 调用方包含公共头文件后能正常链接，自行声明时却查找 _Z8math_addii。用 nm 区分函数名的编码、变量的引用和语言链接。"
chapter: 17
order: 32
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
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

# C 库编出 math_add，C++ 找 `_Z8math_addii`：extern C 解决的是符号名对不上

这一篇是重读经典 C 系列的第三十二案。咱们比较过 [C 和 C++ 目标文件的符号表](30-object-file-c-vs-cpp.md)。现在咱们把 C++ 调用方和 C 库的 `.o` 链到一起，看 `extern "C"` 到底解决了什么。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/32-extern-c-mixed-language/`，`mathlib.c` 和 `mathlib.h` 是咱们的 C 库，`caller_with_extern.cpp` 是正确的调用方，`caller_without_extern.cpp` 是错误的调用方。`run.sh` 帮咱们把 C 库编成 `.o`，两个调用方的 `.o` 也各编出来了，看各自找什么符号，再各链接了一遍。咱们用的是 GCC 16.2.1（x86_64）。

## C 库

咱们看 `mathlib.c`：

```c
#include "mathlib.h"

int g_calls = 0;

int math_add(int a, int b) {
    ++g_calls;
    return a + b;
}
```

咱们写的 `mathlib.h` 是标准的 C 头文件写法：

```c
#ifndef MATHLIB_H
#define MATHLIB_H

#ifdef __cplusplus
extern "C" {
#endif

extern int g_calls;
int math_add(int a, int b);

#ifdef __cplusplus
}
#endif

#endif
```

咱们在 C 下预处理这个头文件，`__cplusplus` 是未定义的，所以两处条件编译里的内容都跳过了。`g_calls` 和 `math_add` 的声明却都还在。换成了 C++ 编译器，它定义了 `__cplusplus`，两个声明外面就多了一层 `extern "C"`。

脚本把 C 库编成了 `.o`，咱们只看 `nm` 里标了 `T` 或 `D` 的行：

```text
0000000000000000 T math_add
```

咱们只看到 `T math_add`，因为 `g_calls` 是初始化为 0 的全局变量，放在了 `.bss` 里。您把脚本里的过滤去掉，就能看到被滤掉的 `B g_calls`。

## 正确的调用方

咱们在 `caller_with_extern.cpp` 里 include 这个头：

```cpp
#include "mathlib.h"
#include <cstdio>

int main() {
    int r = math_add(2, 3);
    std::printf("math_add(2,3)=%d g_calls=%d\n", r, g_calls);
    return 0;
}
```

咱们把它编成 `.o`，它找的符号：

```text
                 U g_calls
                 U math_add
```

咱们看到的两个 `U` 都是未定义引用，一个对上了库里的 `B g_calls`，另一个对上了 `T math_add`。链接过了，输出的是 `math_add(2,3)=5 g_calls=1`。

## 错误的调用方

咱们再看 `caller_without_extern.cpp`。下面只摘 `main` 前面的声明，您看它没包含库的头文件，自己写了函数和变量的声明：

```cpp
#include <cstdio>

int math_add(int a, int b);      // 没有 extern "C"
extern int g_calls;
```

咱们把它编成 `.o`，它找的符号：

```text
                 U math_add(int, int)
```

脚本用的是 `nm -C`，所以咱们看到的是还原后的 `math_add(int, int)`。您去掉 `-C` 再查，看到的就是 `_Z8math_addii`。可变量 `g_calls` 的名字怎么没了？咱们在配套目录里另编一遍，去掉脚本里的 `-O2`：

```bash
g++ -c caller_without_extern.cpp -o /tmp/math-call.o
nm /tmp/math-call.o
```

咱们仍然能看到 `U printf` 和加法函数的引用，却找不到 `g_calls` 的名字。您往下读配套文件里的 `main` 就明白了，它只调用了加法函数和打印函数，没用到这个变量的值。

咱们再看链接这一步。脚本去掉了 `undefined reference to`，只打印找不到的名字。下面咱们从链接器的原始诊断里摘出错误信息，省去了前面的文件位置：

```text
undefined reference to `math_add(int, int)'
```

链接器要找的是 `_Z8math_addii`，而库里加法函数的名字是 `math_add`，咱们这回就没能链接成功。

## 语言链接还约定了什么

咱们给函数声明写上 `extern "C"`，函数名和函数类型就有了 C 语言链接。您对照刚才的符号表看。`math_add` 编出来的名字就是 `math_add`，而不是 `_Z8math_addii`。

不过您要把这个结果用到别的接口上，还得看实现和平台的约定：

- **调用约定**。本机的 x86_64 System V 环境下，两种声明都用 `edi` 和 `esi` 传整数参数，用 `eax` 返回结果。语言链接跟名称编码和调用约定的关系由实现决定。
- **类型检查**。C++ 仍按自己的转换规则检查 `math_add(int, int)`。咱们另试了 `math_add(1.5, 2.5)`，从 `double` 转成 `int` 可以编过，开 `-Wconversion` 能看到警告。
- **反向调用**。C 代码也可以调 C++ 实现提供的 C 接口。咱们在 C++ 侧定义带 C 链接的函数，头文件里给 C 编译器看的部分用 C 能理解的声明。
- **异常**。`extern "C"` 不等于 `noexcept`。要给 C 调用方用，咱们可以在 C++ 实现里捕获异常，转换成约定的错误码，不要指望异常能安全穿过任意 C 代码。

## g_calls 为什么没有修饰名

这里的 `g_calls` 在全局命名空间，按本机的 Itanium C++ ABI，像它这样的变量用的是原名。您给它套上具名的命名空间再按 C++ 链接编译，就能在符号里看到命名空间了。光凭外部链接判断不了名字是否修饰。

咱们让两个编译器读同一个头文件，双方就能看到一致的声明。您再看错误的版本，它只写了 `g_calls` 的声明，所以这次链接验证不了它的声明是否正确。

## 一张表

```text
                C 库编出      C++ 带 extern "C"   C++ 不带
函数            math_add      找 math_add          找 _Z8math_addii
全局变量        g_calls       找 g_calls           仅声明，未引用
链接            --            过                    undefined reference
调用约定        System V      System V             System V
```

## 这些差别提醒了什么

您还可以拿 SQLite 的头文件 `sqlite3.h` 试试，找找里面的 `#ifdef __cplusplus`，再看需要调用的函数有没有放在 `extern "C"` 里面。

咱们写公共头文件时也可以用上面的条件编译。调库时您要是看到 `undefined reference to xxx(int, int)`，可以用 `nm` 对照两个目标文件里的原始名字，再查调用方看到的声明。

## 参考

- [语言链接](https://eel.is/c++draft/dcl.link) 讲的是函数名、函数类型和变量名的语言链接。
- [异常说明](https://eel.is/c++draft/except.spec) 解释了 `noexcept` 的作用。
- [对照 C 和 C++ 的目标文件](30-object-file-c-vs-cpp.md)，咱们可以看到 `.o` 里的原始名字和 `nm -C` 还原的函数签名。

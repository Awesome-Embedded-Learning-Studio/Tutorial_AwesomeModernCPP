---
title: "= 号对花括号：3.7 截成 3 放行，int b{3.7} 当场拦下"
description: "同一组数换两种初始化。int a = 3.7 带警告编过得 3，char c = 300 带警告得 44。换花括号后 int b{3.7} 和 char d{300} 直接报 narrowing conversion。Widget w() 声明了函数，Widget obj{} 定义了对象，obj.value 是 7。"
chapter: 17
order: 37
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "整数溢出对窄化：同样多了 1，UBSan 只报了加法"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# = 号对花括号：3.7 截成 3 放行，int b{3.7} 当场拦下

这一篇是重读经典 C 系列的第三十七案，写给在 `=` 和 `{}` 之间拿不定主意的您。咱们把同一个 3.7 装进 `int`，用了等号初始化的程序还能运行，换花括号就编不过了。要是您换个整数试试，花括号检查的又是什么？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/37-init-vs-brace-init/`。咱们在 `c01_copy.c` 里写了两个用等号初始化的例子。`run.sh` 用 GCC 16.2.1 分别编译了 C17 和 C++11 两个版本，您能看到打开 `-Wconversion` 后的警告和运行结果。`c02_float.cpp` 和 `c03_char.cpp` 用的是花括号。到了 `c04_parse.cpp` 和 `c05_member.cpp`，咱们会碰到一行看着像在定义对象的代码，编译器却把它当成了函数声明。这就是常说的最烦人的解析，英文资料里的叫法是 most vexing parse。

## = 号放行的两次窄化

咱们把 `c01_copy.c` 里的两处初始化放在一起看：

```c
#include <stdio.h>
int main(void) {
    int a = 3.7;
    char c = 300;
    printf("a=%d c=%d\n", a, c);
}
```

咱们在 C17 和 C++11 下都收到了两条警告，两回的输出也一样：

```text
conversion from 'double' to 'int' changes value from '3.7000000000000002e+0' to '3' [-Wfloat-conversion]
overflow in conversion from 'int' to 'char' changes value from '300' to '44' [-Woverflow]
a=3 c=44
```

编译器在第一行印出了比源码更长的小数。本机的 `double` 不能精确表示 3.7，转成 `int` 时去掉了小数部分，剩下的 3 在目标范围内。第二行说的是另一件事，咱们给的 300 本来就是整数，可本机的普通 `char` 装不下它。GCC 在本机给出的结果是 44，咱们不能指望换个平台也得到相同的值。您还可以试试[用编译选项改变普通 `char` 的符号](47-platform-int-width-char-sign.md)。

## 花括号把同样的值拦下了

咱们把两处初始化都改成了花括号，分别放到了两个文件里：

```cpp
int b{3.7};
char d{300};
```

咱们在 C++11 档下得到了两句报错：

```text
c02_float.cpp             c++11   error: narrowing conversion of '3.7000000000000002e+0' from 'double' to 'int' [-Wnarrowing]
c03_char.cpp              c++11   error: narrowing conversion of '300' from 'int' to 'char' [-Wnarrowing]
```

您看两行诊断都带着 `-Wnarrowing`，不过编译器拒绝它们的理由略有不同。C++11 的列表初始化把浮点到整数的转换归为窄化，即使写的是浮点常量也不例外。整数之间的转换要看取值范围。如果目标类型装不下源类型的全部值，常量表达式还有一个例外：它的具体值能让目标类型精确表示就行。本机的 `char` 装不下 300，所以第二行也没通过。

## 最烦人的解析：Widget w() 声明的是函数

要是花括号里什么都没填，您把它换成圆括号，还能拿到一个对象吗？咱们在 `c04_parse.cpp` 里试了两种写法，您看看 `w` 和 `obj` 哪个能用来读成员 `value`：

```cpp
#include <cstdio>
#include <type_traits>
struct Widget {
    int value = 7;
};
int main() {
    Widget w();
    static_assert(std::is_function<decltype(w)>::value, "function");
    Widget obj{};
    std::printf("function=%d value=%d\n", std::is_function<decltype(w)>::value, obj.value);
}
```

咱们用 C++11 编过了，不过编译器还给了一句警告：

```text
c04_parse.cpp             c++11   warning: empty parentheses were disambiguated as a function declaration [-Wvexing-parse]
```

在 C++11 的语法里，`Widget w();` 声明了一个没有参数、返回 `Widget` 的函数。咱们用 `decltype(w)` 取出 `w` 的类型，`std::is_function` 检查的就是这个类型。这里的 `static_assert` 通过了，说明咱们声明的确实是函数，所以这一行没有调用构造函数。

您要构造对象就可以写成 `Widget obj{}`，花括号消除了歧义。`run.sh` 关掉了有关函数声明的警告再编译运行，咱们得到的输出是：

```text
function=1 value=7
```

`function=1` 印证了 `w` 的类型确实是函数，`value=7` 来自 `obj` 的默认成员初始化。咱们再用 `c05_member.cpp` 试试把函数当作对象来访问成员：

```cpp
struct Widget {
    int value;
};
Widget w();
int n = w.value;
```

您看编译器给出的理由：

```text
c05_member.cpp            c++11   error: request for member 'value' in 'w', which is of non-class type 'Widget()'
```

编译器看到的 `w` 类型是 `Widget()`，也就是一个返回 Widget 的函数。您自然没法从函数里取出名为 `value` 的数据成员。

## 一张表

| 写法 | 编译判决 | 结果 |
|---|---|---|
| `int a = 3.7` | 警告 -Wfloat-conversion，编过 | a=3 |
| `char c = 300` | 警告 -Woverflow，编过 | c=44 |
| `int b{3.7}` | error: narrowing conversion | 编不过 |
| `char d{300}` | error: narrowing conversion | 编不过 |
| `Widget w()` | 函数声明，警告 -Wvexing-parse | w 是函数类型 |
| `Widget obj{}` | 对象，花括号无歧义 | value=7 |

## 这些差别提醒了什么

::: warning
咱们用等号初始化时收到了 GCC 的警告，不过程序仍然能运行。您如果打算用 `static_cast` 明确表示愿意转换，还得自己核对目标类型的取值范围，显式转换不会替您检查数据有没有丢失。
:::

如果您看到 `T x();` 后面紧跟着 `x.value`，不妨回到声明所在的那一行，看看作者原本想写的是不是 `T x{}`。要是整数的值到运行时才知道呢？咱们换两组输入，看看[整数转换前的范围检查](40-overflow-vs-narrowing.md)是怎么做的。

## 参考

- [cppreference：列表初始化与窄化转换](https://cppreference.cn/cpp/language/list_initialization)

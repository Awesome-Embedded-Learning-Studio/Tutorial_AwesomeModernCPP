---
chapter: 2
order: 4
title: C++ 位运算：从二进制到位掩码
description: 用编辑器的三个显示开关学习 C++ 位运算、掩码和位字段。
difficulty: beginner
platform: host
cpp_standard: [14, 20]
reading_time_minutes: 14
prerequisites:
  - 基本数据类型
  - 条件语句
tags: [cpp-modern, host, beginner, 入门, 基础]
---

# C++ 位运算：从二进制到位掩码

假设咱们给编辑器做三个显示选项：显示行号、自动换行、显示空白字符。只在程序里用，三个 `bool` 就挺好。现在加个需求：设置文件里有一个整数，专门存这三个选项。读到 `5` 时，怎么知道用户开了哪几个？关掉行号，又怎么保证别顺手把空白字符也关了？

## 从右边数，第一个是第 0 位

咱们约定最低三位的用途。最右边是第 0 位，往左是第 1 位和第 2 位：

| 位编号 | 2 | 1 | 0 |
| --- | --- | --- | --- |
| 显示选项 | 空白字符 | 自动换行 | 行号 |
| `5` 的低三位 | 1 | 0 | 1 |

所以 `5` 表示行号和空白字符开着，自动换行关着。代码里可以把这个数写成 `0b101u`：`0b` 是二进制字面量的前缀（C++14 起），这个小字面量加 `u` 后是 `unsigned int`。咱们只写了三位，不代表变量只有三位；纸上省略的是左边那些零。

第 0、1、2 位单独打开时，对应的值分别是 `1`、`2`、`4`。如果配置文件里存的是 `6`，可以先拆成 `4 + 2`，看出空白字符和自动换行开着。下面咱们用掩码直接问「第 1 位开了吗」，不必每次都把整个数拆一遍。

## 先对齐，再逐位算

拿 `0b0101u` 和 `0b0011u` 对着算。下面只抄低四位，先自己算一遍最右边那列：

| 运算 | 每一位怎么算 | 结果的低四位 |
| --- | --- | --- |
| `a & b`（与） | 两边都是 `1` 才保留 `1` | `0001` |
| `a \| b`（或） | 至少一边是 `1` 就写 `1` | `0111` |
| `a ^ b`（异或） | 两边不同才写 `1` | `0110` |
| `~a`（取反） | 把 `0` 和 `1` 互换 | `1010` |

`~` 会翻转整个无符号值的各位，表里没抄出来的高位也会翻。还有个容易手滑的地方：`&` 按位算，`&&` 判真假。拿表里的两个数，`a & b` 的结果是整数 `1`；`a && b` 的结果是 `true`，因为两个数都非零。换成 `0b0100u` 和 `0b0010u` 再试试：它们都非零，但没有哪一位同时为 `1`。

移位用 `<<` 和 `>>`。对这篇使用的 `unsigned int`，左移时右边补 `0`，右移时左边补 `0`，移出去的位丢掉。比如 `0b0101u << 1` 得到 `0b1010u`，`0b0101u >> 1` 得到 `0b0010u`。咱们先用左移做一件具体的事：把 `1u` 的那个 `1` 挪到指定位置。

```cpp
const unsigned int kLineNumbers = 1u << 0;
const unsigned int kWordWrap = 1u << 1;
const unsigned int kShowWhitespace = 1u << 2;
```

这三个数叫**掩码**。`kWordWrap` 的低三位是 `010`，那个 `1` 指出咱们关心的位置。`flags` 存的是开关状态，掩码存的是打算操作哪些位；别把这两个数当成一回事。

## 检查开关，再动手改

先回到开头的 `flags = 0b101u`。拿 `010` 和它做按位与，结果是 `000`，说明自动换行没开。判断放进 `if` 就是 `if ((flags & kWordWrap) != 0u)`。其余两位原来是什么，不影响这次检查。

要修改状态，还是用刚才那组掩码：

| 要做什么 | 写法 | 为什么其他位不变 |
| --- | --- | --- |
| 打开自动换行 | `flags \|= kWordWrap` | 其他位和 `0` 做或 |
| 关闭行号 | `flags &= ~kLineNumbers` | 取反后，其他位和 `1` 做与 |
| 切换空白字符 | `flags ^= kShowWhitespace` | 其他位和 `0` 做异或 |

清零这一行值得多看一眼。拿 `flags & kLineNumbers` 确实用到了按位与，但它**只留下行号位**。咱们要清掉的恰好是这一位，所以先用 `~` 把掩码反过来，再做按位与。

拿开头的 `101` 手算一遍：行号掩码是 `001`，取反后低三位是 `110`。于是 `101 & 110` 得到 `100`，最右边的行号位变成了 `0`，最左边的空白字符还留着。再关一次行号，结果还是 `100`。如果对原来的 `101` 连做两次 `flags ^= kLineNumbers`，第二次就会把刚关掉的行号翻回来。收到「关闭行号」的指令时，咱们不能用切换来代替。

如果想一起检查行号和自动换行，可以用 `kLineNumbers | kWordWrap` 拼出 `mask`。`(flags & mask) != 0u` 问的是「有没有一个开着」；`(flags & mask) == mask` 才是在问「是不是都开着」。例如只开了自动换行，前者成立，后者不成立。

## 实战演练：只关掉行号

把这段存成 `editor_flags.cpp`（host，C++14 起）。咱们先打开行号和自动换行，再关掉行号，看看自动换行有没有一起被关掉。

```cpp
#include <iostream>

int main()
{
    const unsigned int kLineNumbers = 1u << 0;
    const unsigned int kWordWrap = 1u << 1;
    unsigned int flags = kLineNumbers | kWordWrap;
    flags &= ~kLineNumbers;

    if ((flags & kLineNumbers) != 0u) {
        std::cout << "line numbers: on\n";
    } else {
        std::cout << "line numbers: off\n";
    }

    if ((flags & kWordWrap) != 0u) {
        std::cout << "word wrap: on\n";
    } else {
        std::cout << "word wrap: off\n";
    }
}
```

```bash
g++ -std=c++14 -Wall -Wextra -o editor_flags editor_flags.cpp
./editor_flags
```

如果用 MinGW GCC 生成的是 `editor_flags.exe`，运行时带上 `.exe` 后缀。

预期输出：

```text
line numbers: off
word wrap: on
```

试试把 `flags &= ~kLineNumbers` 里的 `~` 删掉再运行。原本要关掉的行号反而留了下来；用纸上的 `011` 和 `001` 对一下，就知道另外一位是在哪儿没的。

## 连续几位也能存一个小整数

编辑器再加个字号档位，允许填 `0` 到 `3`。低三位已经给了开关，咱们就用第 3、4 位一起存档位。假设设置值是 `0b1'10'011u`：最右边的 `011` 还是那三个开关，中间的 `10` 是档位，左边的 `1` 留给别的设置。单引号只帮咱们分组，不影响数值。

读档位时，先用掩码把别的位清掉，再右移 3 位，把 `10` 搬到最低两位。只右移会把左边那个 `1` 一起带下来，读到的是二进制 `110`，也就是 `6`。

```cpp
unsigned int settings = 0b1'10'011u;
const unsigned int kFontMask = 0b11u << 3;
const unsigned int old_font = (settings & kFontMask) >> 3;  // 2

settings = (settings & ~kFontMask) | (1u << 3);              // 0b1'01'011u
const unsigned int new_font = (settings & kFontMask) >> 3;  // 1
```

写档位多一步：先清掉旧的两位，再把新值移过去。要是省掉清零，旧的 `10` 跟新的 `01` 一做或，就写成了 `11`。这里写入的档位 `1` 已知在 `0` 到 `3` 之间；如果档位来自输入，得先检查它能不能装进两位，免得移过去以后碰到旁边的设置。

## 两个容易漏掉的边界

::: warning 位运算和比较混用时，给掩码表达式加括号
`flags & mask != 0u` 会按 `flags & (mask != 0u)` 解析。比如 `flags` 是 `010`、`mask` 也是 `010`，本来该查第 1 位，不加括号却会拿 `flags` 去和 `1` 做与，查成了第 0 位。写成 `(flags & mask) != 0u`。
:::

移位量不能为负，也不能达到或超过**左操作数提升后的位宽**。比如在 `unsigned int` 为 32 位的平台上，`1u << 31` 合法，`1u << 32` 是未定义行为。位号如果来自输入，先检查范围再移位；固定的第 0、1、2 位没有这个麻烦。

:::: details 小整数和负数移位（选读）

别看到 `std::uint8_t` 就以为取反只在 8 位里发生。在 `std::uint8_t` 存在的实现上，`~byte` 会先把这个 8 位无符号值提升为 `int`，结果类型也是 `int`。若只需要低 8 位，再显式转回 `std::uint8_t`。

有符号负数的右移规则也变过：C++20 之前由实现定义，C++20 起按向负无穷舍入的除法计算。做标志位时用无符号类型，咱们就不用把这些规则一起带进来。

::::

## 小结

看到 `flags & mask`，先问掩码里的 `1` 指向哪里；看到 `flags &= ~mask`，先确认取反前哪些位是 `1`。把这两行在纸上走一遍，比背整张优先级表管用。到了下一章，您可以把重复的掩码检查收进一个函数。

## 动手试试

第一题是挑战题，第一次学可以先做后两题。第 2、3 题直接写在 `main` 里就够了。

### 练习一（挑战）：只用整数算术和位运算求较大值

给定两个 `int` 值 `a` 和 `b`，写一个求较大值的函数；相等时取任意一个。只允许用整数算术、位运算和整数类型转换完成选择。不能用比较运算（如 `<`、`>`、`==`）、`bool`、`!`、`&&`、`||`，也不能用 `if`、`switch`、`?:`、循环、`abs` 或 `std::max` 等库函数。

验收环境是 x86-64 GCC，开启 C++20 和 `-O2`。求较大值的函数体不得含无条件跳转 `jmp` 或条件跳转（如 `je`、`jg`）；测试代码不受此限。至少测两负数、异号、相等，以及 `INT_MIN` 和 `INT_MAX` 的两种传入顺序。不能依赖有符号整数溢出。

提示：直接用 `int` 相减不稳。先想好差值需要多宽，再想怎么把差值的最高位变成选择掩码。

:::: details 参考答案

把下面的函数单独存成 `max_without_jump.cpp`。验收环境的 `int` 是 32 位，两个 `int` 的差可以装进 `std::int64_t`。咱们先把差转成 64 位无符号值，再把最高位挪到最低位：差为负时得到 `1`，差非负时得到 `0`。用 `0` 减它，就得到全 `1` 或全 `0` 的无符号掩码。

以 `INT_MAX` 减 `INT_MIN` 为例，差是 `4'294'967'295`，32 位 `int` 装不下。这里在减法之前转换 `a`；如果写成 `static_cast<std::int64_t>(a - b)`，减法已经在 `int` 里做完了，转得太晚。

```cpp
#include <cstdint>

int max_without_jump(int a, int b)
{
    const std::int64_t diff = static_cast<std::int64_t>(a) - b;
    const auto sign = static_cast<std::uint64_t>(diff) >> 63;
    const auto mask = 0u - static_cast<unsigned int>(sign);
    const auto lhs = static_cast<unsigned int>(a);
    const auto rhs = static_cast<unsigned int>(b);
    return static_cast<int>((lhs & ~mask) | (rhs & mask));
}
```

掩码全 `1` 时保留 `b`，否则保留 `a`。最后一步用到 C++20 的整数转换规则：把对应的 `unsigned int` 值转换回 `int`，得到原来选中的数，即使它是负数。

```bash
g++ -std=c++20 -O2 -S -masm=intel max_without_jump.cpp -o max_without_jump.s
```

打开 `.s` 检查这个函数，不用猜编译器有没有跳转。无跳转是对这份编译产物的要求，不是 C++ 对这段源码的保证。平时求最大值，优先写清楚；这道题的限制是为了练习掩码。

::::

### 练习二：修改显示选项

沿用正文的三个开关，令 `flags = 0b0101u`。依次开启自动换行、关闭行号、翻转空白字符显示，写出每一步的低四位。最后判断自动换行和空白字符显示是「至少开了一个」还是「两个都开了」。每次只修改目标位。

:::: details 参考答案

```cpp
unsigned int flags = 0b0101u;
flags |= 1u << 1;     // 0111
flags &= ~(1u << 0);  // 0110
flags ^= 1u << 2;     // 0010
const unsigned int kMask = (1u << 1) | (1u << 2);
```

`(flags & kMask) != 0u` 成立，`(flags & kMask) == kMask` 不成立。最后只开着自动换行。

::::

### 练习三：只替换整数中的三位

`settings = 0b1011'0110u` 的第 4～6 位保存亮度等级（`0` 到 `7`）。先用掩码和右移读出当前亮度，再把亮度改成 `5`，保留其他所有位。写出更新后的低八位，并再次读取亮度。

:::: details 参考答案

```cpp
unsigned int settings = 0b1011'0110u;
const unsigned int kField = 0b111u << 4;
const unsigned int old_level = (settings & kField) >> 4;
settings = (settings & ~kField) | (5u << 4);
const unsigned int new_level = (settings & kField) >> 4;
```

原亮度是 `3`。先把字段清零，再放入 `5`；低八位变成 `1101'0110`，重新读到 `5`。如果只用 `|` 写入新值，旧字段里该变成 `0` 的位还会留着。

::::

## 参考资料

- [cppreference：内建位运算与移位](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Bitwise_logic_operators)，含 C++20 前后的移位规则。
- [cppreference：运算符优先级](https://en.cppreference.com/w/cpp/language/operator_precedence.html)，对照比较和按位与的优先级。
- [cppreference：整数字面量](https://en.cppreference.com/w/cpp/language/integer_literal.html)，含 C++14 的 `0b` 和数字分隔符。
- [cppreference：整数转换](https://en.cppreference.com/w/cpp/language/implicit_conversion.html#Integral_conversions)，含 C++20 转回有符号整数的规则。

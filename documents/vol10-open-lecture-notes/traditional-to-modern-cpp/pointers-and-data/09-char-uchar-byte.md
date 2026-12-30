---
title: "char 和 unsigned char 对 std::byte：同样左移 1 位，结果有 258 和 2"
description: "用 0x41 比较字符输出、加法和位运算，再让 0x81 左移 1 位。unsigned char 提升成 int，std::byte 仍返回字节，也能和另一个字节比大小。"
chapter: 17
order: 9
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "C 字符串对 string 和 string_view：改了 1 个字符，哪 2 份仍是 green"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# char 和 unsigned char 对 std::byte：同样左移 1 位，结果有 258 和 2

这一篇是重读经典 C 系列的第九案，写给用 `unsigned char` 存了报文，却在日志里看到了字母 `A` 的您。咱们想看的明明是数值 `65`。要是把字段的类型换成 `std::byte`，原来能写的加法、比较和左移，哪些还能写？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/09-char-uchar-byte/`。您在目录里跑 `./run.sh`，脚本用 GCC 16.2.1 的 C17 档编 `octets.c`，用它的 C++17 档编 `octets.cpp`。咱们给三种类型的变量都赋了 `0x41`，再拿最高位为一的 `0x81` 比较左移。脚本还会把三处试着混用类型的表达式逐个交给 G++。

## C 里一个字符也能加一

```c
char c = 0x41;
unsigned char u = 0x41;
printf("char: %c plus=%d shift=%d less=%d\n", c, c + 1, c << 1, c < 0x42);
printf("unsigned char: %c plus=%d shift=%d less=%d\n", u, u + 1, u << 1, u < 0x42);
```

```text
char: A plus=66 shift=130 less=1
unsigned char: A plus=66 shift=130 less=1
```

在咱们的电脑上，`%c` 按字符印出来的是 `A`。到了加法和移位表达式里，参与运算的小整数会提升到 `int` 再算。您把 `char` 换成 `unsigned char`，能表示的数的范围变了。可您再对照上面两行的 `plus` 和 `shift`，同样的加法和移位仍然能算，结果也没变。

## C++17 的两个左移符号

```cpp
std::byte b{0x41};
std::cout << "stream: " << c << ' ' << u << " numbers: " << c + 1 << ' ' << u + 1 << '\n';
```

```text
stream: A A numbers: 66 66
byte: number=65 shift=130 mask=1 less=1
```

请您看输出第一行的第二个 `A`。它对应的是 `std::cout` 那行里插入的 `u`，选中的是字符输出。换成 `u + 1` 后交给输出流的已经是整数了。第二行的 `65` 来自 `std::to_integer<int>(b)`，咱们明确选了整数类型才把结果交给输出流。

`b << 1` 也用了 `<<`，左操作数的类型却是字节，所以做的是移位。咱们还取了 `b & std::byte{0x0f}`，把留下的低四位转成整数印出来是 `1`。末尾那个 `less=1` 来自 `b < std::byte{0x42}` 的比较结果。您可以直接比较两个字节的大小，不用为了比较把它们都转成整数。

## 把高位移出去以后

只试 `0x41` 看不出结果类型的差别。咱们在 C++ 版里让编译器检查类型，再换一个高位有数据的输入：

```cpp
static_assert(std::is_same_v<decltype(u << 1), int>);
static_assert(std::is_same_v<decltype(b << 1), std::byte>);
u = 0x81;
b = std::byte{0x81};
```

```text
high: unsigned_shift=258 byte_shift=2
```

这里 `unsigned char` 的值能装进 `int`，提升后左移的结果也留在 `int` 里，所以 `258` 还在。`std::byte` 的移位结果仍是一个字节，咱们本机的一个字节有八位，超出八位的部分没保留下来。您要是想拿两个字节拼一个较宽的整数，得在移位前转到足够宽的无符号整数类型，等移完再转就迟了。

::: warning 咱们没有拿普通 char 试高位输入
普通 `char` 的符号由实现决定。这里拿它演示的是正值 `0x41`，您不能从第一组相同的输出推断任意输入下它都和 `unsigned char` 一样。
:::

## 一张表

| 您要写的表达式 | 本机的 `unsigned char u` | C++17 的 `std::byte b` |
| --- | --- | --- |
| 加上整数 `1` | 得到整数 | `b + 1` 编不过 |
| 交给 `std::cout` | 按字符印 | `std::cout << b` 编不过 |
| 和整数 `0x42` 比大小 | 可以 | `b < 0x42` 编不过 |
| 和同类型的值比大小 | 可以 | 也可以 |
| 左移一位 | 表达式类型为 `int` | 表达式类型为 `std::byte` |

您可以对照表中的前三行去看脚本里的 `ADD`、`STREAM`、`MIXED_ORDER`。G++ 都报了找不到匹配的运算符，分别指向的是 `+`、`<<` 和 `<`。

## 这些差别提醒了什么

如果您接手的是字符输出接口，日志里出现 `A` 并没有改掉缓冲区的内容，咱们换个输出表达式就能查到数值。要是字段的内容还没解码，您只需要复制或取其中几位，写成 `std::byte` 可以让误加一的地方在编译时就显出来。等读出了协议里的计数，再换成整数去做加法就行了。

## 参考

- [cppreference：std::byte](https://en.cppreference.com/w/cpp/types/byte.html)，列出了移位、位运算和同类型比较。
- [cppreference：整数提升](https://en.cppreference.com/w/cpp/language/implicit_cast.html)，看小整数什么时候会变成 `int`。

---
title: "结束符对显式长度：读进 5 字节，strlen 却只数了 2 个"
description: "同一段含零数据，fread 读了 5 字节，数组占 6 字节。strcmp 判相等，memcmp 比到第 5 字节才分出不同，string_view 的两种构造也给出了不同长度。"
chapter: 17
order: 7
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "数组形参对数组引用：20 字节进了函数，怎么有一边只剩 8"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 结束符对显式长度：读进 5 字节，strlen 却只数了 2 个

这一篇是重读经典 C 系列的第七案，写给习惯在读完文件后用 `strlen` 算实际长度的您。咱们故意在正中间放了一个零字节，看看后面的 `c` 和 `d` 是读文件的时候就丢了，还是读完才让咱们自己给忽略了。

## 怎么做这个实验

您可以在 `code/volumn_codes/traditional-to-modern-cpp/07-nul-bytes-length-vs-terminator/` 里执行 `./run.sh`。脚本用 `printf 'ab\000cd'` 在临时目录里生成了一个不带换行的文件，再分别把它重定向给 `packet.c` 和 `packet.cpp` 编出来的程序。咱们用 GCC 16.2.1 的 C17 和 C++17 档，两版读文件用的都是 `fread`，免得读入方式也跟着变了。

## C 的三个长度各量了什么

```c
char data[sizeof "ab\0cd"] = {0};
const char other[] = "ab\0cX";
size_t n = fread(data, 1, sizeof data - 1, stdin);
if (n != sizeof data - 1 || ferror(stdin)) return 1;
```

`sizeof` 里面的字面量有个您手写的 `\0`，末尾还有编译器补的结束符，所以数组开了六个字节。咱们把数组清零后只让 `fread` 写到倒数第二格，最后一格仍保留着原来的零。每项的大小是一个字节，所以返回的项数就等于读到的字节数。

```text
C: read=5 sizeof=6 strlen=2
61 62 00 63 64 | 00
```

竖线是程序印的，左边才是文件里的数据，右边是咱们自己留的零。您沿着十六进制那一行往后看，文件里的 `63 64` 都在。`strlen` 从头数到第一个 `00` 就停了，连刚找到的零也不算进长度，所以它只报了 `2`。

## 两个字符串相等，两段数据呢

咱们把末尾的 `d` 换成了 `X`，得到了 `other`。如果您用 `strcmp` 判断改过的内容还相不相同，得到的就是下面第一个结果：

```text
strcmp=0 memcmp4=0 memcmp5_positive=1
```

`strcmp(data, other)` 比到两边的 `ab` 都结束了，就判定两个字符串相等了。咱们换成 `memcmp` 再试。您只比前四个字节的话，虽然已经越过了零字节，可两边紧跟着的都是 `c`。直到把长度改成读到的 `n`，第五个字节才参与了比较。程序印的是 `memcmp(data, other, n) > 0` 的真假，别把这个 `1` 当成 `memcmp` 必须返回的差值。

## C++17 的视图能不能留下 d

```cpp
std::string_view text(data);
std::string_view bytes(data, n);
std::string_view other("ab\0cX", 5);
```

```text
C++: text=2 bytes=5 tail=d equal=0
```

`text` 和 `bytes` 借的都是刚读进来的 `data`。您只传一个字符指针，构造函数就得靠结束符确定字符串的长度。把 `n` 也传进去的好处是，中间的零也占一个位置，`bytes.back()` 就能取回末尾的 `d`，和借用字面量的 `other` 比较也能分出不同。

## 一张表

| 咱们要问什么 | 用什么查 | 本次得到的结果 |
| --- | --- | --- |
| 缓冲区放得下多少字节 | `sizeof data` | 6 |
| 从文件读到了多少字节 | `fread` 的返回值，每项 1 字节 | 5 |
| 开头那段 C 字符串有多长 | `strlen(data)` 或 `text.size()` | 2 |
| 文件内容的最后一项是什么 | `bytes.back()` | `d` |

::: warning 末尾留零和中间含零是两回事
咱们这回读进来的第三个字节就是零，`strlen` 到这里就停了，根本没用到末尾预留的零。要是您读进来的数据里没有零，末尾留的零才会成为结束符。`fread` 不会替您补零。如果您把整个数组填满了也没找到零，再拿它调用 `strlen` 就成了未定义行为。
:::

## 这些差别提醒了什么

咱们顺着读文件的代码往下查，特别留意哪一行丢掉了 `n`。即使读入和存储都保留了完整数据，等您把它交给只收 `const char*` 的比较函数，零字节后面的内容也可能不再参与比较。要比较两份变长的数据，长度不同就已经能判定它们不相等了。长度相同再按共同的长度去比，别拿一边的容量去读另一边。

## 参考

- [cppreference：fread](https://en.cppreference.com/w/c/io/fread.html) 和 [strlen](https://en.cppreference.com/w/c/string/byte/strlen.html)，核对各自数的是什么。
- [cppreference：strcmp](https://en.cppreference.com/w/c/string/byte/strcmp.html) 和 [memcmp](https://en.cppreference.com/w/c/string/byte/memcmp.html)，核对比较范围和返回值符号。
- [cppreference：string_view 的构造函数](https://en.cppreference.com/w/cpp/string/basic_string_view/basic_string_view.html)，看接收长度的版本怎样处理零字符。

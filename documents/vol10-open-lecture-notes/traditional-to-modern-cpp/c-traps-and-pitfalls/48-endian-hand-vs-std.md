---
title: "手写移位对 std::byteswap：3 种写法都生成相同的 4 字节"
description: "把 0x12345678 编成大端报文。C17 的移位与 htonl 得到 12 34 56 78，C++23 用 std::endian 判断本机顺序再决定是否反转。"
chapter: 17
order: 48
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "32 位目标对 64 位目标：long 从 4 字节变成 8，int 仍是 4"
cpp_standard: [20, 23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 手写移位对 std::byteswap：3 种写法都生成相同的 4 字节

这一篇是重读经典 C 系列的第四十八案，写给调协议时想核对报文字节的您。即使发送端和接收端印出了同一个整数，您也未必知道线上每个字节的顺序。咱们把报文定成高位字节在前，只比较要交给发送函数的那段内存，不用真的连上网络。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/48-endian-hand-vs-std/`。`network.c` 用 GCC 16.2.1 的 C17 档编译，而 `network.cpp` 用 C++23。咱们让 `run.sh` 把 `c01_old.cpp` 单独交给 C++20 档，只看旧标准下的编译诊断。接着咱们再比较 `network.c` 和 `network.cpp` 各自印出的字节。

## 按数值取字节，还是复制对象的表示

协议给定的样本是 `uint32_t x = 0x12345678u`。咱们在 C 里用移位把要发的字节挪到最低端，再把移位的结果转成 `unsigned char`。下面是生成 `wire` 和 `net` 的两段代码：

```c
for (unsigned i = 0; i < 4; ++i)
    wire[i] = (unsigned char)(x >> (24 - 8 * i));
uint32_t n = htonl(x);
memcpy(net, &n, 4);
```

咱们在第一轮右移了 24 位，取到的是 `12`，后面三轮依次取到了 `34`、`56`、`78`。第二段用的是本机 `<arpa/inet.h>` 里的 `htonl`，它把 32 位的值转成网络字节序。咱们直接复制转换后对象的 4 个字节，再用 `memcmp` 对照两个数组的内容。两个数组印出来的都是 `12 34 56 78`。

## C++ 的反转函数不知道协议要哪一端在前

`std::endian` 从 C++20 开始就能用了。咱们这边的 `native` 等于 `little`，`std::bit_cast` 把 `x` 的对象表示复制给字节数组后，您看到的顺序和协议要求的正好相反。下面是 C++ 程序的完整输出：

```text
little
78 56 34 12
12 34 56 78
```

咱们从输出的首行认出了本机的字节序。您再看 `network.cpp` 里的 `static_assert`，它要求本机的字节序等于 `little` 或 `big`。这样咱们只要判断是不是小端就够了：

```cpp
constexpr bool little = endian::native == endian::little;
constexpr auto n = little ? std::byteswap(x) : x;
```

`std::byteswap` 做的是无条件反转。这里的条件表达式让大端目标保留原值，咱们没在大端目标上运行。

您还得留意标准版本的差别。`<bit>` 在 C++20 就能包含了，可咱们编译 `c01_old.cpp` 时收到的第一句诊断是：

```text
error: 'byteswap' is not a member of 'std'
```

您对照一下前面编过的 `network.cpp`，咱们给它选的是 C++23，`std::byteswap` 正是在这个版本里加入标准库的。

## 一张表

| 生成报文的办法 | 您拿到的东西 | 本机按地址递增读出的字节 |
|---|---|---|
| 右移再截取 | 直接生成的数组 | `12 34 56 78` |
| `htonl` | 转换后整数的对象表示 | `12 34 56 78` |
| `endian` 配 `byteswap` | 按本机顺序决定是否反转的结果 | `12 34 56 78` |

## 这些差别提醒了什么

::: warning
如果您已经调用了 `htonl`，又按第一段的移位办法从结果中取出高位字节，就在本机的小端环境里把顺序改了两回。两段代码用的都是原始数值，您只需要选其中一段。
:::

您排查报文时可以像配套程序那样把协议给的字节直接写进断言。只做一次编码再解码的往返测试，两端要是同样写反了，读回的整数仍有可能和输入相等。

## 参考

- [cppreference：C++20 的 std::endian](https://cppreference.cn/cpp/types/endian)
- [cppreference：C++23 的 std::byteswap](https://cppreference.cn/cpp/numeric/byteswap)
- [Linux 手册：htonl 与网络字节序](https://man7.org/linux/man-pages/man3/byteorder.3.html)

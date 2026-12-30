---
title: "每次插入前都 reserve，为什么反而更慢"
description: "听说 vector 扩容会搬移元素，于是每次插入前都 reserve(size + 1)，结果容量每一步都恰好等于元素个数，下一次插入必然重分配。重载 operator new 数分配，给元素加带计数的移动构造，一万个元素每次预留的版本分配一万次、搬移四千九百九十九万五千次，耗时 12 毫秒，自然增长只分配 15 次、搬移一万六千次，五次量下来耗时 0.013 毫秒上下。搬移次数恰好是 n(n-1)/2，元素翻倍搬移翻四倍。一次预留是 1 次分配、0 次搬移。标准 vector.capacity 一节写明重分配只在当前容量小于参数时发生。这种写法咱们没找到还能用的场合，reserve 该在循环外按估计值调一次。"
chapter: 16
order: 2
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - vector
  - 容器
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "缓存命中了，为什么还在加载数据:try_emplace 的第二个参数"
  - "循环还没走完，脚下的数组换了地方:范围 for 里 push_back"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 每次插入前都 reserve，为什么反而更慢

您要是写过 `std::vector`，可能听说过它扩容的时候会搬移已有元素，于是想赶在扩容之前就把容量留够的。您手边有 g++ 或者 clang++ 就够了，调试器是用不上的。读完这篇您能说清 `reserve` 在什么条件下反而逼着 `vector` 每一步都扩容，知道移动次数是随着元素个数平方增长的，也知道 `reserve` 该在什么样的时机调。

## 一片好心办的坏事

写这段代码的人想要的只是省掉扩容。他听说了 `reserve` 能预留容量，于是咱们看到他每次插入之前都调了一回，把容量预留到刚好装得下下一个元素的位置。配套代码放在了 `code/volumn_codes/ineffective-cpp/02-reserve-before-every-insert/`，`ineffective.cpp` 的头一种模式就是这段:

```cpp
std::vector<Tracked> v;
for (int i = 0; i < n; ++i) {
    v.reserve(v.size() + 1);   // 容量恰好等于 size，下一次插入必然扩容
    v.emplace_back(i);
}
```

咱们重载了全局的 `operator new` 来数分配次数，给元素类型 `Tracked` 加了一个带计数的移动构造。编译选项咱们选了 `-O2`，编译器挑了 g++ 16.2.1，元素个数取了 1000、10000、20000 三档。两种写法的六行输出咱们按一档一组并排拼成了一张表，咱们在 `allocs` 那一列数分配次数，搬移次数咱们记在 `moves` 那一列，`ms` 那一列咱们记耗时:

```text
                        n       allocs      moves        ms
reserve every time   1000        1000     499500     0.217
natural growth      1000          11       1023     0.002
reserve every time  10000       10000   49995000    13.157
natural growth      10000          15      16383     0.015
reserve every time  20000       20000  199990000    55.446
natural growth      20000          16      32767     0.045
```

咱们回到表上的 `allocs` 和 `moves` 两列，每次预留的版本插入一万个元素分配了一万次，搬移了将近五千万次，自然增长的版本只分配了 15 次，搬移了一万六千多次。这一篇里耗时的差距是真的，一万个元素的时候每次预留的版本要 12 毫秒上下，自然增长的版本只要 0.013 毫秒上下，差了将近一千倍。这一组数出自另一轮五次重复的测量，表里的 13.157 和 0.015 是单次采集的，量级是一致的。

## 容量刚好够，就是下次一定要扩

咱们追到了 `reserve` 的一个细节里:它只在请求的容量大于当前容量的时候才重新分配，标准在 `[vector.capacity]` 里写明重分配当且仅当当前容量小于 `reserve` 的参数时发生，保证的只是分配之后容量不小于参数。重新分配之后的容量恰好就是请求的那个数、`vector` 一点都不多留，咱们测到的只是 libstdc++ 自己的做法，libstdc++ 就是 g++ 自带的标准库实现，标准对这一点是没有要求的，别的实现完全可以在参数之上多留一点。写这段代码的人每次要的都是 `size + 1`，所以每一次预留之后，容量都变成了恰好等于元素个数的样子，下一个元素一插进来就又装不下了，只能再分配一次更大的，再把已有的全部搬过去。咱们把头六步的容量和缓冲区地址打出来，六行都是原样的:

```text
before insert: size=0 capacity=1 data=0x5acd2bea4020  -> after: size=1 capacity=1 data=0x5acd2bea4020
before insert: size=1 capacity=2 data=0x5acd2bea5050  -> after: size=2 capacity=2 data=0x5acd2bea5050
before insert: size=2 capacity=3 data=0x5acd2bea4020  -> after: size=3 capacity=3 data=0x5acd2bea4020
before insert: size=3 capacity=4 data=0x5acd2bea5050  -> after: size=4 capacity=4 data=0x5acd2bea5050
before insert: size=4 capacity=5 data=0x5acd2bea4020  -> after: size=5 capacity=5 data=0x5acd2bea4020
before insert: size=5 capacity=6 data=0x5acd2bea5050  -> after: size=6 capacity=6 data=0x5acd2bea5050
```

容量每一步都是和元素个数相等的，缓冲区的地址每一步都在 `0x…4020` 和 `0x…5050` 两个位置之间来回跳，那是刚释放的旧块立刻被新块拿来复用的痕迹。第 `i` 次插入要搬移前面已有的 `i - 1` 个元素，搬移的总数就是把 0 到 `n - 1` 全加起来，咱们把它写成 `n * (n - 1) / 2`。咱们拿三档的数字对了一下，一档都没有差的:

```text
n=  1000 moves=   499500  n*(n-1)/2=   499500
n= 10000 moves= 49995000  n*(n-1)/2= 49995000
n= 20000 moves=199990000  n*(n-1)/2=199990000
```

这个式子咱们再读一遍，它是按平方增长的，元素个数每翻一倍的时候，搬移次数就是原来的四倍，耗时也就跟着翻了两番，咱们前面六行表里就摆着例子。每次预留的写法从 10000 到 20000 那两行，耗时从 13 毫秒涨到了 55 毫秒。自然增长的版本走的是倍增，每次扩容做的事都是把容量翻一倍，所以分配次数是对数级的，搬移的总数也不到元素个数的两倍。

## 怎么改

`reserve` 该在什么样的时机调，咱们查了标准 `[vector.capacity]`，那里写明的是它只改变容量、不改变元素个数，预留之后的插入就不再重分配了，再分配要等到某次插入让元素个数超过容量的时候才会发生。配套的 `fixed.cpp` 给了两条路。头一条路是提前知道总量的时候调一次:

```cpp
std::vector<Tracked> v;
v.reserve(n);
for (int i = 0; i < n; ++i) v.emplace_back(i);
```

咱们把 `fixed` 程序一万个元素那一档的输出贴在下面，两行里头一行是头一条路一次预留的结果，第二行是第二条路什么都不做的结果，它的 `ms` 和前面主表里自然增长的 0.015 不是同一次采集:

```text
reserve once:      n= 10000 allocs=     1 moves=        0 ms=   0.015
natural growth:    n= 10000 allocs=    15 moves=    16383 ms=   0.033
```

头一条路走通之后咱们看到的景象是这样的:分配只发生了一回，咱们连一次搬移都没等到。第二条路面对的是不知道总量的场合，咱们干脆就什么都不做了，让 `vector` 按自己的倍数长，15 次分配和一万六千次搬移对于一万个元素来说已经是很好的数字了。两条路的共同点咱们也看到了，循环体里都不再碰容量了。

## 原来的写法什么时候还能用

每次 `reserve(size + 1)` 这样的写法咱们没找到还能用的场合，因为它要省的那次扩容恰恰是它自己造出来的。`reserve` 本身是一件称手的工具，只是有人把它放进了循环。您在循环外面按一个估计值调一次就是件好事，哪怕您估计得并不准，`vector` 也只会按倍增补上后面的部分。真正要避开的就一件事，别让容量每一次都恰好卡在元素个数的上面。

配套代码放在了 `code/volumn_codes/ineffective-cpp/02-reserve-before-every-insert/`，`ineffective` 和 `fixed` 接受的都是一个元素个数参数，您构建好以后自己把 1000、10000、20000 各跑一遍，`allocs` 和 `moves` 两列您对着看就行。

## 参考

- [C++ 标准草案的 `[vector.capacity]`](https://eel.is/c++draft/vector.capacity)
- [cppreference: std::vector::reserve](https://en.cppreference.com/w/cpp/container/vector/reserve)

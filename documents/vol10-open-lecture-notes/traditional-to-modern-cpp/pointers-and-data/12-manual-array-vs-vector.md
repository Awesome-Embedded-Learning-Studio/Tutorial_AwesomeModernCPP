---
title: "手写动态数组对 vector：第 5 次追加扩到 8，清空后还剩多少容量"
description: "两版连续追加 5 个整数，容量都是 1、2、4、4、8。缩短到 2 项后再收缩，clear 后容量仍为 2。扩容前后地址数值相同也不能沿用旧指针。"
chapter: 17
order: 12
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - vector
  - 内存管理
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "指针加长度对 std::span：3 个区间逐段比，两版的和都一致，下标 3 却出了子区间"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 手写动态数组对 vector：第 5 次追加扩到 8，清空后还剩多少容量

这一篇是重读经典 C 系列的第十二案，写给手上还留着动态数组里某个元素地址的您。咱们取出第二个整数的位置，往末尾又添了一个数。要是扩容前后印出来的地址一模一样，您敢接着用原来的指针吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/12-manual-array-vs-vector/`，您可以在目录里跑 `./run.sh`。咱们用 GCC 16.2.1 的 C17 档编 `array.c`，用它的 C++17 档编 `vector.cpp`。两边用的都是空数组，依次追加的整数从 `1` 到 `5`，每回都印出当前的容量。后面的 `2/8` 表示数组里有两个元素，已经备好了八个元素的位置。

## C 的 realloc 成功了，旧指针怎么办

`Array` 里保存的是 `data`、`size` 和 `capacity`。咱们给它定的增长办法是空的时候申请一个位置，装满了就翻倍。下面的函数只管调整存储，传进来的 `n` 是能放下的元素数：

```c
static int resize_storage(Array* a, size_t n)
{
    if (!n || n < a->size || n > SIZE_MAX / sizeof *a->data) return 0;
    int* next = realloc(a->data, n * sizeof *next);
    if (!next) return 0;
    a->data = next;
    a->capacity = n;
    return 1;
}
```

为什么不把返回值直接赋给 `a->data`？咱们申请的是非零大小，失败时原来的存储还在。您要是让空指针把唯一的地址盖掉，清理时就找不回原来的存储了。所以这里等 `next` 有值才改 `data` 和容量，失败时调用方还能用原来的指针释放存储。

```text
C capacity: 1 2 4 4 8 index1=2
address_changed=0
```

第四次追加结束的时候，程序把 `&a.data[1]` 转成 `uintptr_t` 存下它的数值。等第五次追加触发了扩容，咱们从新的 `a.data` 重新取地址，比较的是转换后的两个整数。程序印了 `0`，说明本次地址的数值没变。可您看取值用的 `a.data[saved]`，其中 `saved` 存的是下标 `1`，咱们没用扩容前的指针去读。

::: warning 原地扩充成功也要重新取指针
C17 里非零大小的 `realloc` 成功后，原来的分配已经结束了。即便返回地址的数值没变，您也得从返回的指针重新定位元素。程序留下的是扩容前转换好的整数，没在扩容后拿失效的指针做比较。
:::

## vector 替咱们做了哪一部分

C++ 版的循环里只写了 `v.push_back(i)` 来追加元素。咱们同样在第四次追加后保存了地址的整数值，得到的结果是：

```text
C++ capacity: 1 2 4 4 8 index1=2
address_changed=1
```

两边的容量变化一模一样，增长的原因却得分别查。C 的翻倍是咱们写在 `push` 里的，本机 libstdc++ 碰巧给出了同样的序列。C++17 没有要求每个 `vector` 都按相同的倍数增长。能确定的是第五个元素放不进原来的四个位置，所以 `push_back` 要重新分配，指向旧元素的指针和引用也就失效了。

咱们这里能留下下标，是因为新元素都加在了末尾，原来的第二项仍排在第二位。要是您从开头插入一个数，即使下标还在有效的范围内，它对应的也可能已经是另一个元素。

## 缩短、收缩和清空各做了什么

```cpp
v.resize(2);
v.shrink_to_fit();
v.clear();
v.shrink_to_fit();
```

配套在这些调用之间分别印了 `size()` 和 `capacity()`。咱们在 C 版里也做了对应的操作。咱们只改了 `size`，让数组里只剩开头的两个元素。等印出了大小和容量，咱们才调 `resize_storage` 收回空余的位置。清空时只把 `size` 改成了零，等到程序结束的时候才调 `free`。

## 一张表

| 操作 | C 的大小 / 容量 | C++ 的大小 / 容量 |
| --- | --- | --- |
| 追加完 5 项 | 5 / 8 | 5 / 8 |
| 只保留头两项 | 2 / 8 | 2 / 8 |
| 请求收回空余位置 | 2 / 2 | 2 / 2 |
| 清空元素 | 0 / 2 | 0 / 2 |
| 对空容器再请求收缩 | 直接 `free`，不再访问 | 0 / 0 |

您看 `clear()` 返回的时候，`size()` 已经归零了，容量却原样保留了下来。这是它该有的行为。而 `shrink_to_fit()` 只是请求，库可以保留原来的容量，本次从 `8` 到 `2` 再到 `0` 都是咱们实际看到的结果。要是发生了重新分配，原来指向元素的引用也得重新取。

## 这些差别提醒了什么

如果您处理完一批数据还要接下一批，咱们可以把 `vector` 留在循环外，每回处理完了就调 `clear()`，让下一批接着用现有的容量。可您不能因为容量还在，就从已经清空的容器里取第二项。手写版本只改计数的办法也限于这里的整数，换成自己持有资源的对象，还得安排每个元素的析构。

## 参考

- [cppreference：C 的 realloc](https://en.cppreference.com/w/c/memory/realloc.html)，分别看成功和失败后旧指针的状态。
- [cppreference：push_back](https://en.cppreference.com/w/cpp/container/vector/push_back.html) 和 [resize](https://en.cppreference.com/w/cpp/container/vector/resize.html)，核对增长和缩短的影响。
- [cppreference：clear](https://en.cppreference.com/w/cpp/container/vector/clear.html) 和 [shrink_to_fit](https://en.cppreference.com/w/cpp/container/vector/shrink_to_fit.html)，留意收缩请求能否得到保证。

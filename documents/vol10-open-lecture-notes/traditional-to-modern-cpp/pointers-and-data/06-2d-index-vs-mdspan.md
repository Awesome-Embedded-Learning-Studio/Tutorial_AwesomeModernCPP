---
title: "手算下标对 std::mdspan：16 个位置都对，行列写反却错了 12 个"
description: "把 16 个 int 排成 4 行 4 列，手算和默认布局都在第 1 行第 3 列读到 7。交换行列读到 13，换布局又能从另一对坐标改写同一个元素。"
chapter: 17
order: 6
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - array
  - 容器
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "指针加长度对 std::span：3 个区间逐段比，两版的和都一致，下标 3 却出了子区间"
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 手算下标对 std::mdspan：16 个位置都对，行列写反却错了 12 个

这一篇是重读经典 C 系列的第六案，写给在图像缓冲区里写过 `p[i * width + j]` 的您。把乘法交给 C++23 的 `std::mdspan` 以后，要是咱们仍把行和列传反了，编译器能替咱们发现吗？您要是只拿对角线上的点来验，得到的结果还真能全对。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/06-2d-index-vs-mdspan/`，您在目录里跑 `./run.sh` 就行。咱们用 GCC 16.2.1 的 C17 档编 `grid.c`，再用它的 C++23 档编 `grid.cpp`。两个程序都按 `a[k] = k` 填满了 `int a[16]`，这样每回读到的值正好告诉咱们走到了第几个下标。C++ 版还保留了手算的表达式，两种读法用的就是同一个数组。

## 把乘法写在 C 的哪里

```c
static int cell(const int* p, size_t i, size_t j)
{
    return p[i * 4 + j];
}
```

咱们的行号和列号都从零数。要找第 `1` 行第 `3` 列的元素，得跨过一整行的 `4` 个数，再往右数 `3` 个就读到了 `7`。如果您把两个实参调个位置，光是行号就让咱们跨过了三行：

```text
C: (1,3)=7 (3,1)=13 diagonal=10
```

脚本里还试了 `(2,2)`。您就算把 `cell` 里的乘法改到 `j` 身上去，两个 `2` 交换了位置，算出来的也还是 `10`。所以咱们要查行列有没有写反，得挑个行号和列号不相等的点。

## 让视图替咱们算偏移

`std::mdspan` 表示的是多维视图。咱们让它借用 `a`，再用 `std::extents` 把每一维的元素个数写进类型。下面两个视图看的是同一个数组：

```cpp
using Shape = std::extents<std::size_t, 4, 4>;
std::mdspan<int, Shape> m(a);
std::mdspan<int, Shape, std::layout_left> columns(a);
```

```text
right: (1,3)=7 (3,1)=13 diagonal=10
right strides=4,1 left strides=1,4
matches=16 changed_if_swapped=12
```

`stride` 说的是步长。您只把某一维的下标加一，看看一维数组的下标跟着加多少。默认的 `layout_right` 让最右边那一维走得最密，列号加一只挪了一个元素，而行号加一就得挪四个。`columns` 用了 `layout_left`，两个步长正好反过来了。

咱们还在双重循环里做了两次比较，下面摘的是循环体：

```cpp
equal += (m[i, j] == a[i * 4 + j]);
transposed += (m[i, j] != m[j, i]);
```

咱们回到输出里两个计数并排的那一行。`matches` 印出的 `16` 说明默认布局和手算逐项相同。`changed_if_swapped` 数出了 `12` 个不相同的值，剩下的恰好就是对角线。要是数组里填的全是同一个数，您看第二个计数就查不出转置了，所以咱们特意让每个位置填不同的值。

## 写进去的数还在原数组里吗

咱们把 `m[1, 3]` 改成了 `99`，回头读了一遍原数组，又按另一种布局读了两回：

```text
write: a[7]=99 left[3,1]=99 left[1,3]=13
```

您拿 `columns` 看时，得用 `(3,1)` 才能读回刚改的数。换布局只改了从坐标到下标的算法，没把数组里的内容重新排列一遍。

## 一张表

| 咱们问哪个位置 | 手算 `i * 4 + j` | 默认布局 | `layout_left` |
| --- | --- | --- | --- |
| 写入前的 `(1,3)` | 7 | 7 | 对应下标 13 |
| 写入前的 `(3,1)` | 13 | 13 | 对应下标 7 |
| 改完 `a[7]` 去哪里读 99 | `a[7]` | `m[1, 3]` | `columns[3, 1]` |

::: warning 少写一个下标跟写反了不同
脚本用 `-DONE_INDEX` 试了 `m[1]`，G++ 报的错是 `no match for 'operator[]'`。可您把行列交换以后，下标的个数仍然是两个，各自的取值也都在范围内，所以编译器没有报错。别把维数检查当成了对行列含义的检查。
:::

## 这些差别提醒了什么

读到老代码里计算偏移的乘法，咱们可以问问那个乘数到底是可见的列数，还是相邻两行开头相隔的元素数。咱们实验里用的两个数恰好相同。如果每行末尾还有额外的填充，拿可见的宽度去套默认布局，到了下一行就会读错。您可以在首行末尾和下一行开头各取一个点，按原数组的偏移核对过再选布局。

## 参考

- [cppreference：C++23 的 std::mdspan](https://en.cppreference.com/w/cpp/container/mdspan.html)，看维度和布局各由哪个模板参数决定。
- [cppreference：std::layout_right](https://en.cppreference.com/w/cpp/container/mdspan/layout_right.html)，核对默认布局的步长。

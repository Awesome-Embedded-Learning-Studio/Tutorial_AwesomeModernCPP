---
title: "从一千万个数里挑最大的 10 个，全排序多比了多少次？"
description: "从一千万个整数里取最大的 10 个。按升序全排后取末尾 10 个，早前三遍的用时中位数约为 590 毫秒。让 partial_sort 按降序排好前 10 个，中位数约为 3 毫秒。两种算法的比较次数也相差这么多吗？"
chapter: 16
order: 17
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - vector
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "在 map 上用 std::find_if，一万条线性扫了六百倍"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从一千万个数里挑最大的 10 个，全排序多比了多少次？

咱们把一千万个数从小到大排好，从排好序的数组末尾往回取，就能拿到最大的几个数。可您要是把取到的数另存起来，剩下的那些数谁在前谁在后，接下来还有人要看吗？

## 排好以后，从末尾往回取

您可以在仓库里打开配套目录：

```text
code/volumn_codes/ineffective-cpp/17-full-sort-for-top-k/
```

咱们在 `ineffective.cpp` 里用种子 `42` 生成一千万个随机整数，等到数据复制进了 `v` 才开始计时。请您看 `sort` 后面的循环，程序从末尾取了 10 个数，把它们的和记在 `sink` 里。下面省去了开头的 8 行注释和一个空行：

```cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

int main() {
    constexpr int N = 10000000, K = 10;
    std::vector<int> data(N);
    std::mt19937 rng(42);
    for (auto& x : data) x = static_cast<int>(rng());

    long long sink = 0;
    auto v = data;
    auto t0 = std::chrono::steady_clock::now();
    std::sort(v.begin(), v.end());                  // 全排序
    for (int i = 0; i < K; ++i) sink += v[N - 1 - i];
    auto t1 = std::chrono::steady_clock::now();
    std::printf("sort: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("sink=%lld\n", sink);
    return 0;
}
```

请您在配套目录里分别编译两个程序。`ineffective.cpp` 只给出全排序的时间，局部排序的时间要运行 `fixed.cpp` 才能看到。原版文件头的注释用了另一组数字，咱们这里按程序实际印出的结果来比。

咱们在 Linux x86_64 上用 g++ 16.2.1 和 libstdc++ 复测，按下面的命令打开 `-Wall -Wextra`，没有收到编译器的警告：

```bash
g++ -std=c++17 -O2 -Wall -Wextra ineffective.cpp -o /tmp/full_sort
g++ -std=c++17 -O2 -Wall -Wextra fixed.cpp -o /tmp/partial_sort
/tmp/full_sort
/tmp/partial_sort
```

咱们早前的计时用的是 `-std=c++17 -O2`，当时没有加上面的警告选项。下面是那轮全排序头一遍的输出：

```text
sort: 621781 us
sink=21474819389
```

这一回咱们给一千万个数排序再求和，花了约 621 毫秒。后两遍的用时是 591769 和 583547 微秒。可您只看这几次的用时，还不知道排出完整的次序要比多少次。

## 同样取最大的几个数，比较次数差多少

如果只排好要取的那一段，咱们可以用 `partial_sort`。您看 cppreference 列的比较次数，哪一项和要取的个数有关？

```text
std::sort:          O(N·log(N)) comparisons
std::partial_sort:  Approximately N·log(M) comparisons
```

`N` 是整个区间的长度，`M` 是要排好序的那一段的长度。您往回看程序里的 `K`，它就是这里的 `M`。

咱们用以二为底的对数估个量级。一千万的对数约为 23，代进全排序的式子，算出的数是两亿多。要是只取最大的 10 个数，`log(10)` 的值约为 3.3，代进另一个式子得到的是三千多万。您别把这些估算当成程序一定会做的比较次数。

咱们可以给算法传一个比较器，也就是负责判断两个数谁在前的函数对象。在比较器里记一次数要不了几行，不过您在配套的两个程序里都找不到计数器。

请您复制一份 `ineffective.cpp`，保留 `main` 里生成随机数的代码。从声明 `sink` 的那一行起，直到函数末尾的右花括号之前，咱们都换成下面的代码：

```cpp
    long long full = 0, part = 0;
    auto v = data;
    auto w = data;
    std::sort(v.begin(), v.end(), [&](int a, int b) {
        ++full;
        return a < b;
    });
    std::partial_sort(w.begin(), w.begin() + K, w.end(), [&](int a, int b) {
        ++part;
        return a > b;
    });
    bool same = std::equal(w.begin(), w.begin() + K, v.rbegin());
    std::printf("full=%lld part=%lld same=%d\n", full, part, same);
```

您看两个比较器里的 `++full` 和 `++part`，每调用一回就给相应的计数器加一。算法可以复制传入的比较器，所以咱们让它通过引用修改外面的计数器。核对结果时咱们另外用 `std::equal`，拿局部排序的前一段和全排序末尾倒过来的数逐个比。核对结果的比较没有计入 `full` 和 `part`。

咱们在本机编译运行这个副本，得到的输出是：

```text
full=279339377 part=10000573 same=1
```

您看 `same` 的值，两个算法选出来的数逐个相同。咱们用全排序的比较次数减去局部排序的比较次数，算出的差是 269338804 次，约合两亿七千万次的差距。您再把两个计数相除，得到的比值约为 28。

咱们用 `sort` 得把所有的数排好，包括余下的九百九十九万九千九百九十个数。换成了 `partial_sort`，咱们可以只要求最大的 10 个数按顺序排在开头。

## 挑出同一组数，还能怎么做

咱们另写了个对照程序，给每种做法都复制了一份相同的输入。请您留意下表里各段的计时终点。全排序和划分后再排序都计到了取出结果的那一步，`partial_sort` 则在排序返回时就停了表。表里最后一行用的是堆，咱们给全部输入建了一个大根堆，每回从堆顶读出当前的最大值。取够了 `K` 个，咱们把结果整理成升序才停表。

咱们把取出的数都整理成升序再逐个核对。下面是早前那轮实验的读数，您不能把它们当成计时范围完全相同的四次算法调用：

```text
std::sort 全排序              588821 us
nth_element 加局部 sort        59770 us
partial_sort                   3615 us
make_heap 加 K 次 pop_heap     60782 us
```

咱们把四组结果逐个比过，最大的 10 个数都对上了。您要是只看前面配套程序里的 `sink`，就只能知道这些数加起来的总和。

`partial_sort` 怎么做到只排一段呢？咱们用的 libstdc++ 把候选数放进一个小根堆，您从堆顶就能读到候选里最小的数。扫描后面的输入时，遇到比堆顶还大的数才换进去，重新调整堆的顺序。扫描结束了再把留下的候选数排好。

您再看 `nth_element`。咱们在这轮实验里沿用默认的升序比较，把目标位置定在了 `v.end() - K`。这样最大的 `K` 个数就留在了末尾，区间两侧各自的顺序没有保证。您要是还想让入选的数按顺序排列，咱们再给末尾那段调用 `sort`。

您还可以用 `make_heap` 把一千万个数建成大根堆。咱们用 `v.front()` 读出堆顶的最大值，把它的副本存进结果数组。`pop_heap` 会把原来的堆顶换到末尾，前面的部分重新组成堆。您这时再调用 `v.pop_back()`，容器的大小才会减一。跟前面只留 10 个候选数的小根堆相比，您这回要对全部数据建堆。

## 让 partial_sort 把最大的数排在开头

咱们在 `fixed.cpp` 里传入了 `std::greater<int>`，比较的时候大数排在小数前面。请您对比求和循环的下标，这回就从开头读了。下面是排序和求和的两行代码，略去了文件头的 3 行注释、一个空行和 6 条包含指令等内容：

```cpp
std::partial_sort(v.begin(), v.begin() + K, v.end(), std::greater<int>());   // 只排前 K 个
for (int i = 0; i < K; ++i) sink += v[i];
```

咱们在早前那轮配套实验里跑了三遍局部排序，连同求和分别用了 3067、2829 和 3105 微秒。您拿开头全排序的首遍用时，除以这里局部排序的首遍用时，得到的比值约为两百。再回头看咱们用计数器量出的结果，全排序的比较次数只是局部排序的二十几倍。咱们不能拿比较次数的比值去推算用时比。

## 要取的数越来越多，用时怎么变

刚才咱们要的只是最前面几个。您可以把要取的个数 `K` 往上调，不过每次都得重新复制原来的输入。咱们另外做的这个实验只计排序的时间，没算上求和的时间。表中的小写 `k` 对应程序里的 `K`：

```text
k=10         3001 us
k=100        3069 us
k=10000      6364 us
k=1000000    334870 us
```

您看最后一行，要取一百万个数的时候，`partial_sort` 用了约 335 毫秒。咱们在同一轮里量到的全排序用时是 607 毫秒，前者已经超过了后者的一半。

再回到前面的复杂度估算。要是您让 `K` 越来越接近总数 `N`，两个对数的值也会越来越接近。咱们试过的这几档里，取千分之一和取十分之一的用时差别很大。您要决定多大的 `K` 值得改用全排序，还得拿自己的输入再测。

## 换成 -O0，比较次数也变了吗

咱们用 `-O0` 关掉优化，重新编译加了 `full` 和 `part` 的计数副本。您拿同一副本在 `-O2` 下的输出逐项对照，两种算法各自的比较次数都没变。咱们开着 `-O2`，仍然能数出约两亿七千万次的差距。

## 如果还要列出完整的名次

假如您接下来还要打印完整的排行榜，咱们用 `sort` 排出的次序就都用得上了。开头的例子只要排好入选的那一组，咱们可以用 `partial_sort`。

您要是想查第 `K` 大的数，可以试试标准库的 `nth_element`。咱们假设 `1 <= K <= N`，用默认的升序比较时，要找的位置是 `v.end() - K`。改用了降序比较，您就得把目标位置换成 `v.begin() + (K - 1)`。它和 `partial_sort` 里用来标记区间末尾的 `v.begin() + K` 差了一个位置。

## 参考

- [std::partial_sort](https://en.cppreference.com/w/cpp/algorithm/partial_sort)，请您对照排好序的区间，看看参数 `middle` 指向的是哪个位置。
- [std::sort](https://en.cppreference.com/w/cpp/algorithm/sort)，咱们可以对照全排序的比较次数上界。
- [std::nth_element](https://en.cppreference.com/w/cpp/algorithm/nth_element)，请您留意目标位置两侧的元素分别满足什么条件。

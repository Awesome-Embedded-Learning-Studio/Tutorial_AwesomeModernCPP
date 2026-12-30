---
title: "批量删除元素，循环里调 erase 搬了五亿回：erase-remove 惯用法省下的功"
description: "对十万个数批量删掉值为 3 的元素。本机循环删除约 28 毫秒，先用 remove 整理再删尾段的一遍是 113 微秒，耗时相差约 250 倍。用计数类型核实两版做了多少次赋值。"
chapter: 16
order: 19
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
  - "查了二十万次，每次都从头遍历：查询多少次才值得建索引"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 批量删除元素，循环里调 erase 搬了五亿回：erase-remove 惯用法省下的功

这一篇是 Ineffective C++ 的第十九案，也是[算法里多做的工作](./)里的第三篇。咱们要从 `vector` 里删掉符合条件的元素，最直白的写法就是循环里看见一个就 `erase` 一个，这么写其实也没有错。

## 一段看起来很合理的删除

咱们要看的代码在 `code/volumn_codes/ineffective-cpp/19-erase-in-loop/`，写它的人要从十万个随机数里删掉所有等于 3 的，写法是在循环里看见了就 `erase`。文件开头 8 行注释加一个空行省了：

```cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

int main() {
    constexpr int N = 100000;
    std::mt19937 rng(3);
    std::vector<int> data(N);
    for (auto& x : data) x = static_cast<int>(rng() % 10);   // 十分之一是 3

    long long erased = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (auto it = data.begin(); it != data.end(); ) {
        if (*it == 3) {
            it = data.erase(it);                 // 每次都搬后面的
            ++erased;
        } else {
            ++it;
        }
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("erase-in-loop: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("erase calls=%lld size=%zu\n", erased, data.size());
    return 0;
}
```

您在配套目录里分别用 `g++ -O2 ineffective.cpp -o /tmp/loop` 和 `g++ -O2 fixed.cpp -o /tmp/batch` 编译，再运行编出来的 `/tmp/loop` 和 `/tmp/batch`。咱们各跑了三遍，下面是循环版头一遍的输出：

```text
erase-in-loop: 28456 us
erase calls=10046 size=89954
```

删掉约一万个元素花了 28 毫秒。咱们另加 `-Wall -Wextra` 编了一遍，没有收到编译器的警告。

## 每次 erase 搬了多少

咱们摘出 cppreference 给 `vector::erase` 写的复杂度说明，省去了链接和字体格式：

```text
Linear: the number of calls to the destructor of T is the same as the number of elements erased, the assignment operator of T is called the number of times equal to the number of elements in the vector after the erased elements.
```

咱们每调一次 `erase(it)`，要填上被删位置的空缺，就得把后面的元素往前挪一格。原来末尾的元素随后销毁。您看循环里的 `it = data.erase(it)`，它接住了返回的迭代器，下一次检查的正好是补到这个位置的元素。

咱们要删的约一万个 3 分散在十万个数里。第一个 3 在下标 33 的位置，排在它后面的有九万九千九百六十六个元素。您把每个 3 后面的元素数加起来，就能算出总的赋值次数。因为咱们从前往后删，前面删掉的元素不会影响后面的计数。

咱们把 `int` 换成包着整数的结构体，让它的赋值运算符每执行一次就把计数加一，填完数组后再把计数器的值清零。循环版一共赋值了五亿零九十六万八千七百六十次。

可咱们把同样的计数方法用在 `fixed.cpp` 里，只数到了八万九千九百二十一次。它用 `remove` 把要留的元素往前挪，再用 `erase` 删掉不再需要的尾段，这就是咱们说的 `erase-remove` 惯用法。第一个 3 之前的 33 个元素不用动，之后每个留下来的元素各搬一次。

多出来的五亿次赋值都用在哪儿了？咱们挑一个要留下的元素，假如它前面排了十个 3，咱们每删一个它就得往前挪一格，合起来挪了十次。

咱们翻本机 libstdc++ 的源码，能看到移动元素的 `_GLIBCXX_MOVE3(__position + 1, end(), __position)`。从 C++11 起这里用的是移动区间的 `std::move`，接着用 `--_M_finish` 和 `destroy` 处理原来的末尾。您把这个 `int` 版本编成汇编，还能看到对 `memmove` 的调用。咱们数的是元素赋值，可不能把它当成函数调用的次数。

## 修法：erase-remove 惯用法

换成了 `fixed.cpp`，咱们省去开头的 3 行注释、一个空行和 5 行头文件，只摘计时区间里删除元素的语句：

```cpp
data.erase(std::remove(data.begin(), data.end(), 3), data.end());
```

本机 libstdc++ 里的 `std::remove` 调用了 `__remove_if`。咱们顺着实现往下看，`__find_if` 找到第一个要删的位置，后面每遇到一个该留的元素，就用 `*__result = _GLIBCXX_MOVE(*__first)` 把它挪到前面的空位。

等 `remove` 返回的时候，咱们拿到的是新逻辑末尾，`vector` 的大小却还没变。尾段的元素仍然有效，可它们的值没有保证。您再调用区间版 `erase` 把尾段删掉，后面已经没有要往前搬的元素了。咱们在修法版第三遍量到 113 微秒。

咱们再看 cppreference 里 `std::remove` 的复杂度说明，公式排版也按前面的方式整理了：

```text
Given N as std::distance(first, last): 1,2) Exactly N comparisons using operator==. 3,4) Exactly N applications of the predicate p.
```

咱们用的是按值比较的重载，十万个元素各比较了一次。末尾的 `erase` 只负责销毁删掉的元素并缩短容器，省去了对整个数组的再次扫描。您再看五亿次对九万次的差别，反复赋值的那部分工作已经省掉了。

## C++20 的 std::erase

C++20 给 `vector` 加了自由函数 `std::erase(data, 3)`，咱们一行就干完了 `erase-remove` 惯用法的两步：

```cpp
std::erase(data, 3);
```

咱们另外用 `-std=c++20` 编译了这个写法，测到的耗时跟惯用法都在一百多微秒的量级。您用 C++11 到 C++17 都可以写前面的惯用法，到了 C++20 也仍然能用，只是多了个直接按值删除的选项。

## -O0 也一样

咱们把计数版的 `-O2` 换成 `-O0` 又跑了一遍，两种写法各自的赋值次数都没变。换回了普通整数，关闭优化后咱们测到的耗时更长了。计数版的五亿次赋值不能拿来推算整数版开 `-O2` 之后的机器指令数。

## 原来的写法什么时候还能用

您只打算删一两个元素，尤其位置靠近末尾的时候，在循环里直接 `erase` 就够了。要按相同的条件批量删除，咱们可以选 `erase-remove` 惯用法，按值删还可以用 C++20 的 `std::erase`。要删的元素都在末尾，咱们可以直接用 `resize` 缩到想要的大小，或者在循环里逐个调用容器的 `pop_back`，留下的元素都不用挪。

## 参考

- [std::vector::erase](https://en.cppreference.com/w/cpp/container/vector/erase) 说明了赋值次数与被删区间之后的元素数量有什么关系，咱们据此核对了约五亿次的结果。
- [std::remove](https://en.cppreference.com/w/cpp/algorithm/remove) 解释了逻辑末尾和尾段元素的状态。您也可以对照[标准草案的 remove 条款](https://eel.is/c++draft/alg.remove)。
- [std::erase (C++20)](https://en.cppreference.com/w/cpp/container/vector/erase2) 讲的是自由函数版本，一行干完惯用法的两步。

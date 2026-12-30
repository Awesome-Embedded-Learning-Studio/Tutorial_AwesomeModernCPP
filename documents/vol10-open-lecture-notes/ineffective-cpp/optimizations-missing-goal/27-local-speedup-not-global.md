---
title: "局部耗时减半，整个请求能快多少：用 Amdahl 定律估算"
description: "用 C++17 给同一批模拟请求计时，算出求平方和占了原来多少时间，再用 Amdahl 定律估算换掉循环能省多少，和整个请求的实测耗时对照。"
chapter: 16
order: 27
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 优化
related:
  - "一千万次操作，虚函数和模板加 switch 各花了多少时间"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 局部耗时减半，整个请求能快多少：用 Amdahl 定律估算

假设您发了个请求，过了 10 毫秒才收到响应。其中有 2 毫秒花在了计算上。如果把计算时间缩短到原来的一半，其他地方都没动，您能少等多久？原来的 8 毫秒还在，加上计算的 1 毫秒，咱们一共还得等 9 毫秒。计算耗时减半了，整个请求只省了 10%。

麻烦的是，您单独给计算函数计时，量得再准也看不出剩下的 8 毫秒。笔者写了两个 C++ 程序来试一试。一个只测计算函数的耗时，另一个在每次计算之后多等了一会儿。

## 一次算两项，怎么知道没少算

每个请求给咱们一个整数 `n`，要算的是从 `0` 到 `n - 1` 的平方和。最直接的写法就是在循环里逐项累加 `i * i`。要让循环的次数减半，咱们可以把相邻的两项合起来算：

```text
i² + (i + 1)² = 2 × i × (i + 1) + 1
```

您拿 `n = 5` 试一下。能凑成对的有 `0² + 1²` 和 `2² + 3²`，还剩了个 `4²`。要是只把偶数的平方乘二，连第一对就算错了，`2 × 0²` 得到的是 0，可咱们要的是 `0² + 1² = 1`。

笔者把两种算法都放在了配套的 `request.hpp` 里。您看上面的等式，每一对都要把相邻两数的乘积乘二再加一。所以循环里只要累加乘积就够了，等循环跑完了再把和乘二，最后加上配对的数目。

```cpp
using U64 = std::uint64_t;

inline U64 compute_slow(U64 n)
{
    U64 sum = 0;
    for (U64 i = 0; i < n; ++i) {
        sum += i * i;
    }
    return sum;
}

inline U64 compute_fast(U64 n)
{
    U64 products = 0;
    U64 i = 0;
    for (; i + 1 < n; i += 2) {
        products += i * (i + 1);
    }
    U64 sum = 2 * products + n / 2;
    if (i < n) {
        sum += i * i;
    }
    return sum;
}
```

回到刚才的 `n = 5`，咱们在循环里得到了 `0 × 1 + 2 × 3 = 6`。整数除法 `n / 2` 给出的是配对数 2，所以 `sum` 是 `2 × 6 + 2 = 14`。这时 `i` 恰好停在了 4，末尾的 `if` 再补上 16，结果就是 30。

::: warning 只把 sum 换成 64 位还不够
如果您把 `i` 写成 32 位的 `int`，算到 `46341 × 46341` 就超出了它的表示范围。C++17 里这样的有符号整数溢出会引发未定义行为，等到加进 `sum` 再转换就晚了。<RefLink :id="1" preview="C++17 草案 [expr] 第 4 段" />

笔者在乘法之前就用了 64 位无符号整数。把本次实验最大的 `n = 400099` 代进平方和公式 `(n - 1) × n × (2n - 1) / 6`，除以 6 之前的乘积是 `128094583287111294`，也在 `std::uint64_t` 的范围内。如果您准备增大输入，就得重新核对中间结果的范围了。
:::

## 把等待也算进请求

笔者用 `n = 0` 到 `5` 检查了空输入和奇偶两种情况。空输入的结果直接跟 0 比，其他输入则用上面的平方和公式核对。

两个程序正式计时用的都是 `400000` 到 `400099`。您在任一个程序里都能看到，咱们把同一个 `n` 分别交给 `compute_slow` 和 `compute_fast`，这样每种算法就各算了 100 次。为了减少执行顺序的影响，咱们每换一个 `n` 就把两种算法的执行顺序对调。每次都是停了表再核对结果。

既然有了公式，咱们为什么还要写两个循环呢？要是您只想求这段连续整数的平方和，确认了中间乘积不会溢出，就可以直接用公式了。笔者在这里特意保留了两个循环，好看看计算耗时减半对整个请求的影响。

两个程序都用 `std::chrono::steady_clock` 量经过的时间。<RefLink :id="2" preview="C++17 草案对 steady_clock 的说明" /> 您看 `measure` 里读时钟的位置：

```cpp
const auto start = Clock::now();
const U64 result = compute(n);
const auto done = Clock::now();
if (wait.count() > 0) {
    std::this_thread::sleep_for(wait);
}
const auto end = Clock::now();
```

笔者在 `ineffective.cpp` 里把 `wait` 设成了零，程序只报告计算的耗时 `done - start`。到了 `fixed.cpp`，笔者用 `sleep_for` 让当前线程在每次计算后等 400 微秒。<RefLink :id="3" preview="sleep_for 阻塞调用线程" /> 这样咱们在同一次调用里既能量到计算的耗时 `done - start`，也能量到整个请求的耗时 `end - start`。

您可以从仓库根目录运行下面的命令。笔者在 x86-64 主机上用 GCC 16.2.1 编译，选的是 C++17。

```bash
set -eu
src=code/volumn_codes/ineffective-cpp/27-local-speedup-not-global
g++ -std=c++17 -O2 -Wall -Wextra -pthread "$src/ineffective.cpp" -o /tmp/local27
g++ -std=c++17 -O2 -Wall -Wextra -pthread "$src/fixed.cpp" -o /tmp/request27
/tmp/local27
/tmp/request27
```

笔者把两个程序连着跑了三轮，下面贴的是第二轮输出。时间的单位是微秒（`us`），每行时间都是各自那 100 次的总和。

```text
100 inputs, checksums: slow 2134117462708004150, fast 2134117462708004150
compute: slow 19757.19 us, fast 10711.73 us, speedup 1.844x
100 inputs, checksums: slow 2134117462708004150, fast 2134117462708004150
slow: compute 21624.12 us, wait 51175.61 us, total 72799.73 us
fast: compute 10655.75 us, wait 51122.31 us, total 61778.06 us
compute share 29.70%, compute speedup 2.029x
request: model 1.177x, measured 1.178x, time saved 15.14%
```

您看，单独跑循环测得的局部加速比是 `1.844`。但把循环放回请求里再算出来的值就不同了。用原来的计算时间除以新的计算时间，得到的是 `21624.12 / 10655.75 ≈ 2.029`。咱们要解释的是请求总共省了多少时间，所以用请求里量出来的这组数。

## Amdahl 定律怎么算

咱们就拿微秒来算。原来这批请求用了 `72799.73` 微秒，去掉计算的 `21624.12` 微秒，还剩下 `51175.61` 微秒的等待。假定等待的时间不变，换上新的计算函数，预计的总耗时就是 `51175.61 + 10655.75 = 61831.36` 微秒。

如果您还没写出新函数，想估一估能省多少时间呢？咱们就假设改完以后，同一批请求的计算耗时恰好是原来的一半。这时用比例就方便了。把原来的请求总耗时记作 `T`，计算占其中的比例记作 `p`，再用 `s` 表示计算部分的加速比。那咱们可以把刚才的加法写成：

```text
不变的部分     = T × (1 - p)
新的计算耗时   = T × p / s
预计总耗时     = T × ((1 - p) + p / s)
整体加速比 S   = T / 预计总耗时 = 1 / ((1 - p) + p / s)
```

最后一行写的就是 Amdahl 定律。康奈尔大学的课程用它估计并行计算的收益。<RefLink :id="4" preview="CS 3410：用不变的部分和能加速的部分估算总耗时" /> 这里咱们没增加线程，只换了求和算法。因为两种算法处理的是同一批请求，而且计算结束了才开始等，所以只要其他耗时不变，就可以这样把两段时间加起来了。

从输出的 `slow` 行能算出 `p = 21624.12 / 72799.73 ≈ 29.70%`。如果计算恰好只花原来的一半时间，咱们就能省下原来总时间的 `29.70% / 2 ≈ 14.85%`。换成实测的局部加速比，预计的整体加速比就是 `72799.73 / 61831.36 ≈ 1.177`。

## 实测比预计少花的 53.30 微秒在哪儿

笔者量到的新请求总耗时是 `61778.06` 微秒，比预计的 `61831.36` 微秒少了一点。您往上看两行 `wait`，原来等了 `51175.61` 微秒，后来等了 `51122.31` 微秒，正好少了 `53.30` 微秒。

您看模拟请求的 `fixed.cpp`，咱们给两种算法安排的等待时间明明都是 400 微秒，为什么等 100 次还会超过 40000 微秒？因为到了 `sleep_for` 指定的时间，系统未必马上就能让等待的线程继续跑。<RefLink :id="5" preview="C++17 草案说明超时返回可能有额外延迟" /> 这里的 `wait` 还算进了判断和读时钟的开销。笔者只用休眠模拟了等待，并没有真的去访问网络。

您要是关心自己能少等多久，注意下面两个除法的分母。咱们用原耗时除以新耗时算出的加速比是 `72799.73 / 61778.06 ≈ 1.178`。算省下的时间占多少，要把少花的时间除以原耗时，`(72799.73 - 61778.06) / 72799.73 ≈ 15.14%`。笔者另外两轮量到的降幅是 14.07% 和 12.85%。

## 要是想让请求少花三成时间呢

就拿第二轮的数据来说，哪怕您能让求和完全不花时间，原来那 `51175.61` 微秒的等待也省不掉。整体加速比的上限是 `1 / (1 - p) ≈ 1.423`，最多省下 29.70% 的时间。那笔者就不会为了达到三成这个目标，继续试着把循环改成一次算四项了。

换成实际的服务，您可以从收到请求一直量到发出响应，看看求和之外到底在等什么。要是发出了查询就能同时做计算，咱们就得留意两段时间有没有重叠。比如计算从 2 毫秒降到了 1 毫秒，可这段时间里查询的结果还没回来，那您就未必能提前 1 毫秒发出响应了。

::: details 用 UBSan 复查两版的整数运算
笔者还用 GCC 的未定义行为检查器（UBSan）跑了两个程序。本次实验的输入都没有触发报错。您可以接着上面的命令运行，检查器会插入额外的检测代码，所以这里不拿耗时做比较。

```bash
san='-fsanitize=undefined -fno-sanitize-recover=undefined'
g++ -std=c++17 -O2 -Wall -Wextra -pthread $san "$src/ineffective.cpp" -o /tmp/local27-ubsan
g++ -std=c++17 -O2 -Wall -Wextra -pthread $san "$src/fixed.cpp" -o /tmp/request27-ubsan
/tmp/local27-ubsan
/tmp/request27-ubsan
```

:::

::: details C++17 草案原文
您可以对照草案的 `[expr]` 第 4 段查看表达式结果超出表示范围时的规定：

```text
If during the evaluation of an expression, the result is not mathematically
defined or not in the range of representable values for its type, the behavior
is undefined.
```

等待时间的说明，笔者引用的是 `[thread.req.timing]` 第 2 段：

```text
Implementations necessarily have some delay in returning from a timeout.
```

:::

<ReferenceCard>
  <ReferenceItem :id="1" title="C++17 草案 N4659：Expressions" url="https://timsong-cpp.github.io/cppwp/n4659/expr#4" />
  <ReferenceItem :id="2" title="C++17 草案 N4659：Class steady_clock" url="https://timsong-cpp.github.io/cppwp/n4659/time.clock.steady" />
  <ReferenceItem :id="3" title="C++17 草案 N4659：Namespace this_thread" url="https://timsong-cpp.github.io/cppwp/n4659/thread.thread.this#7" />
  <ReferenceItem :id="4" title="CS 3410：Modeling Parallel Performance" publisher="Cornell University" url="https://www.cs.cornell.edu/courses/cs3410/2024fa/notes/parallel-perf.html#modeling-parallel-performance" />
  <ReferenceItem :id="5" title="C++17 草案 N4659：Timing specifications" url="https://timsong-cpp.github.io/cppwp/n4659/thread.req.timing#2" />
</ReferenceCard>

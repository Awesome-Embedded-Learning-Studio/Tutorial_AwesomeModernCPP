---
title: "一万个短任务，为什么每次开线程再 join 比直接算慢"
description: "咱们用三种写法求同一组数的平方和，看看循环里的 join 怎么让一万个任务排着队算，再试试让四个线程各算一段。"
chapter: 16
order: 28
difficulty: intermediate
platform: host
reading_time_minutes: 6
tags:
  - host
  - cpp-modern
  - intermediate
  - 并发
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "局部耗时减半，整个请求能快多少：用 Amdahl 定律估算"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一万个短任务，为什么每次开线程再 join 比直接算慢

咱们来算一下从 0 到 9999 这一万个整数的平方和。配套代码里的 `Input` 是个能放一万个 `int` 的数组类型，咱们从 0 开始依次填好数组，所以 `input[7]` 里放的就是 7。

每个数的平方都可以单独算，譬如算 8 的平方，压根儿用不着等 7 的平方算完。可您看下面这段代码，咱们明明给每个数都开了个线程，算 8 的时候，算 7 的那个线程却已经结束了。

```cpp
long long join_each(const Input& input)
{
    long long sum = 0;
    for (std::size_t i = 0; i < input.size(); ++i) {
        long long square = 0;
        std::thread worker([&input, &square, i] { square = sum_squares(input, i, i + 1); });
        worker.join();
        sum += square;
    }
    return sum;
}
```

咱们跟着主线程走到 `i` 等于 7 的时候。主线程创建了一个工作线程，把当前的下标复制给它。<RefLink :id="1" preview="带函数的 std::thread 构造函数会启动新线程。" /> `sum_squares` 算的是左闭右开的区间，所以传进去 `7, 8`，工作线程算的就只有 7 的平方，写到 `square` 里的值是 49。

主线程呢？咱们让它紧接着就调了 `worker.join()`，得等到工作线程结束了才能往下走。<RefLink :id="2" preview="线程结束与对应的 join() 成功返回同步。" /> 您从 `join()` 成功返回的地方往下看，主线程把刚算出来的 49 加到 `sum` 里，执行了 `++i` 才会去创建算 8 的那个线程。

一个平方能算多久？说不定咱们调 `join()` 的时候，工作线程已经结束了。可就算这次 `join()` 立刻返回了，算 8 的线程也得在这之后才创建。咱们一共创建了一万个线程，任意两个求平方的任务都没机会并行。

## 把一万个平方交给四个线程

咱们把 `join()` 挪到创建线程的循环外面。不过，一口气开一万个线程也没什么必要。笔者在 `fixed.cpp` 里把数组分成了四段，让每个线程算其中 2500 个数的平方和。下面摘的是四个线程都创建成功时走的代码，源码还处理了创建到一半失败的情况。

```cpp
std::array<long long, kWorkers> partial{};
std::array<std::thread, kWorkers> workers;
for (std::size_t t = 0; t < kWorkers; ++t) {
    workers[t] = std::thread([&input, &partial, t] {
        const auto first = input.size() * t / kWorkers;
        const auto last = input.size() * (t + 1) / kWorkers;
        partial[t] = sum_squares(input, first, last);
    });
}
for (auto& worker : workers) {
    worker.join();
}
return std::accumulate(partial.begin(), partial.end(), 0LL);
```

这回咱们创建第二个线程时，头一个线程算到哪儿了都行。等主线程走到 `workers[0]` 的 `join()` 时，其余三个线程也都启动了，可以各算各的。至于四段计算在时间上重叠了多少，咱们光看代码可看不出来。

您再看一眼 `partial[t]`。咱们按值捕获了 `t`，所以每个线程都记着自己的下标。每个线程拿 `sum_squares` 里的局部变量累加，算完只写一次自己的数组元素。<RefLink :id="3" preview="不同线程可以并发修改 std::array 中的不同元素。" /> 四次 `join()` 都成功返回了，咱们才在主线程里把四个小计加起来。

::: warning 给总和加个 volatile 行不行？

笔者以前试过让几个线程共用一个累加器 `sink`。咱们只拿那次实验做个对照，本文配套的三种写法都没用 `sink`。

那时笔者用原子计数器给线程分配下标，可两个线程即便领到了不同的数，执行 `sink += x * x` 时读写的还是同一处。笔者用 ThreadSanitizer 检查时，它就报出了两个线程对 `sink` 的读写冲突。

您没法靠 `volatile` 把 `sink += x * x` 变成原子操作。几个线程对 `sink` 的读写之间没有同步，所以这里有数据竞争，程序的行为就没有定义了。<RefLink :id="4" preview="C++17 草案对数据竞争的定义及其后果。" />

:::

## 算完一万个数的平方和要多久

如果不开新线程呢？咱们在主线程里直接调用 `sum_squares(input, 0, input.size())` 就行了。您看 `workload.hpp` 里求平方和的函数，前面两种写法用的也是它，只不过这回咱们一次就把整个数组交给它了。

```cpp
inline long long sum_squares(const Input& input, std::size_t first, std::size_t last)
{
    long long sum = 0;
    for (std::size_t i = first; i < last; ++i) {
        const long long x = input[i];
        sum += x * x;
    }
    return sum;
}
```

咱们在计时前就按顺序填好了数组，计算时用的是只读引用。笔者在 `measure` 里用 `std::chrono::steady_clock` 计时，量的是从调用计算函数到拿到总和花了多久。所以创建线程和 `join()` 都算在内，分段版还包括最后合并小计的时间。打印和验算都放到了计时范围外，算出的总和要是跟平方和公式的结果对不上，程序就会返回非零值了。

您可以在仓库根目录运行下面的命令。笔者用的是 GCC 16.2.1（Linux x86-64，处理器的型号是 i7-13700H），连续跑了三轮，下面贴的是第二轮的输出。

```bash
src=code/volumn_codes/ineffective-cpp/28-thread-per-short-task
g++ -std=c++17 -O2 -Wall -Wextra -pthread "$src/ineffective.cpp" -o /tmp/ineffective28
g++ -std=c++17 -O2 -Wall -Wextra -pthread "$src/fixed.cpp" -o /tmp/fixed28
/tmp/ineffective28
/tmp/fixed28
```

```text
join each: tasks=10000 created=10000 sum=333283335000 time=423112.801 us
direct: tasks=10000 created=0 sum=333283335000 time=2.178 us
four blocks: tasks=10000 created=4 sum=333283335000 time=216.584 us
```

咱们看 `created`，这里填的是代码里启动工作线程的次数。譬如直接算的版本，干活的只有主线程，所以这一栏是 0。再看第一行的写法，咱们多开了一万个线程，算的还是同一万个平方，任务之间也没有多出并行的机会。

第一行花了约 423 毫秒，咱们除以一万就得到了每轮约 42 微秒的平均数。这里面连算平方、累加结果的时间都包括了，咱们没单独量过创建一个线程要多久。何况同一份程序跑了三轮，第一行的总耗时就从约 419 毫秒到 501 毫秒不等。

倒是第二行的 2.178 微秒，让笔者回头看了看汇编。输入都知道了，编译器会不会干脆把答案算好填进去了？这次没有，笔者在两次读时钟之间找到了逐项求平方和的循环。

::: details 看看两次读时钟之间还有没有求和循环

您可以沿用上面的 `src`，加上 `-S` 就能看到 GCC 生成的汇编了。

```bash
g++ -std=c++17 -O2 -Wall -Wextra -pthread -S "$src/fixed.cpp" -o /tmp/fixed28.s
```

笔者在 `main` 里找到头两次 `steady_clock::now()` 调用，中间有这么一段：

```asm
.L64:
    movslq  (%rbx), %rax
    addq    $4, %rbx
    imulq   %rax, %rax
    addq    %rax, %rbp
    cmpq    %rbx, %r12
    jne     .L64
```

咱们还能看到 `imulq` 把刚读出来的数自乘，紧跟着的 `addq` 把平方加到 `%rbp` 里。只要还没走到数组的末尾，`jne` 就又跳回 `.L64` 去读下一个数了。

:::

## 如果下一批数马上就来呢？

要是只求一万项的平方和，笔者会直接在主线程算。咱们把线程创建次数从一万次减到四次，整批耗时降到了约 217 微秒，可直接算完一万项只用了约 2 微秒。上面开的四个线程干完活就退出了，下一批来了还得重新创建。

如果您处理的是连续送来的图像，每帧都有好几块互不依赖的区域要处理，那笔者会试试让工作线程处理完一帧，接着等下一帧的活儿。这才用上了线程池跨批复用线程的好处。咱们可以把头一帧连同线程启动的时间单独量，往后每帧量的是从提交到拿齐结果花了多久。您再拿同一批图像直接算一遍，就能比较两边每帧的耗时了。

哪怕只开一个线程也有合适的时候。譬如咱们让后台线程读下一个文件，主线程接着解析已经读好的文件，等到需要下一份数据的时候才去 `join()`。您要是把 `join()` 写回创建线程的下一行，那主线程就又得等文件读完才能开始解析了。

## 参考资料

::: details C++17 工作草案 N4659 对 join() 的两条规定

咱们在开头靠的是第一条，合并小计时还用到了第二条。<RefLink :id="2" preview="[thread.thread.member] 第 3、4 段" />

```text
Effects: Blocks until the thread represented by *this has completed.

Synchronization: The completion of the thread represented by *this synchronizes with
([intro.multithread]) the corresponding successful join() return.
```

:::

<ReferenceCard title="C++17 工作草案 N4659">
  <ReferenceItem :id="1" title="thread constructors" chapter="[thread.thread.constr]" url="https://www.ece.uvic.ca/~frodo/cppdraft/n4659/html/thread.thread.constr#5" />
  <ReferenceItem :id="2" title="thread members" chapter="[thread.thread.member]" url="https://www.ece.uvic.ca/~frodo/cppdraft/n4659/html/thread.thread.member#3" />
  <ReferenceItem :id="3" title="Container data races" chapter="[container.requirements.dataraces]" url="https://www.ece.uvic.ca/~frodo/cppdraft/n4659/html/container.requirements.dataraces#2" />
  <ReferenceItem :id="4" title="Data races" chapter="[intro.races]" url="https://www.ece.uvic.ca/~frodo/cppdraft/n4659/html/intro.races#20" quotes="Any such data race results in undefined behavior." />
</ReferenceCard>

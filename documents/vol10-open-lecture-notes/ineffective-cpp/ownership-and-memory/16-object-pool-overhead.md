---
title: "为小对象加了对象池，反而慢了四十八倍"
description: "给 60 字节的 Task 加了带锁的对象池，四个线程跑完整批循环，耗时是直接 new/delete 的 48 倍。等一大批对象用完了，池里还留着多少？咱们在 Linux 上另量峰值常驻内存和每个小请求的延迟。"
chapter: 16
order: 16
difficulty: intermediate
platform: host
reading_time_minutes: 11
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "业务用完了，缓存还攥着：只加不减的 map 涨到十倍"
cpp_standard: [14, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 为小对象加了对象池，反而慢了四十八倍

这一篇是 Ineffective C++ 的第十六案，也是所有权与内存组里的第四篇。您多半也听过“new/delete 慢，加个对象池”的说法，咱们这篇就来看看，这个听起来挺合理的做法到底灵不灵。

## 一段看起来很合理的对象池

咱们要看的第一段代码，来自一个特别常见的场景。写这段代码的人，手上有个 60 字节的小对象 Task，程序也要频繁地新建它。他听过 new/delete 慢的说法，就给 Task 加了一个带锁的对象池：用完的对象不还给系统，就攒进了一个空闲列表里，下次要用就直接拿现成的，好省掉 new 和 delete 的开销。

要是每个线程都用自己的空闲列表，不跟别的线程抢锁呢？咱们又写了个线程本地池 `LocalPool`，拿它跟大伙儿共用的带锁池 `LockedPool` 做个对照。两个池都放在了 `pools.h` 里，后面量请求延迟用的也是它们。

```cpp
#pragma once

#include <memory>
#include <mutex>
#include <vector>

#include "task.h"

struct LockedPool {
    std::mutex m;
    std::vector<std::unique_ptr<Task>> free_list;

    Task* acquire()
    {
        std::lock_guard<std::mutex> lk(m);
        if (free_list.empty()) return new Task();
        Task* p = free_list.back().release();
        free_list.pop_back();
        return p;
    }

    void release(Task* p)
    {
        std::lock_guard<std::mutex> lk(m);
        free_list.emplace_back(p);
    }
};

struct LocalPool {
    static thread_local std::vector<std::unique_ptr<Task>> free_list;

    static Task* acquire()
    {
        if (free_list.empty()) return new Task();
        Task* p = free_list.back().release();
        free_list.pop_back();
        return p;
    }

    static void release(Task* p)
    {
        free_list.emplace_back(p);
    }
};
```

您看 `LockedPool` 里的两处 `lock_guard`，从列表取对象的时候拿了一次锁，放回去的时候还得再拿一次。咱们给 `LocalPool` 的列表加了 `thread_local`，每个线程只用自己的列表，就不用为访问列表抢锁了。<RefLink :id="1" preview="C++17 草案：线程存储期和线程退出时的析构" />

咱们再看 `ineffective.cpp` 里的 `t0` 和 `t1`。从启动第一个线程之前就开始计时了，一直要等到所有的 `join()` 都返回才停。

```cpp
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#include "pools.h"

thread_local std::vector<std::unique_ptr<Task>> LocalPool::free_list;

template <class Acquire, class Release>
long long bench(int T, int N, Acquire acq, Release rel) {
    std::vector<std::thread> ts;
    auto t0 = std::chrono::steady_clock::now();
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&, t] {
            for (int i = 0; i < N; ++i) {
                Task* p = acq();
                consume(p, t);
                rel(p);
            }
        });
    }
    for (auto& th : ts) th.join();
    auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
}

int main() {
    constexpr int T = 4, N = 1000000;
    LockedPool pool;
    std::printf("T=%d N=%d each\n", T, N);
    std::printf("new/delete:  %lld us\n", bench(T, N, [] { return new Task(); }, [](Task* p) { delete p; }));
    std::printf("locked pool: %lld us\n", bench(T, N, [&] { return pool.acquire(); }, [&](Task* p) { pool.release(p); }));
    std::printf("local pool:  %lld us\n", bench(T, N, [] { return LocalPool::acquire(); }, [](Task* p) { LocalPool::release(p); }));
    return 0;
}
```

咱们把 `task.h` 里的字段数一下，一个 `int` 的 `id`，再加上 `data` 数组里的 14 个 `int`。笔者这里一个 `int` 占 4 字节，量出来的 `sizeof(Task)` 正好是 60。

```cpp
#pragma once

struct Task {
    int id;
    int data[14];                            // 60 字节(4+56，对齐 4)
};

void consume(Task* p, int t);
```

咱们把 `consume` 放在单独的 `sink.cpp` 里。您看，整个函数就只写了一个 `id`：

```cpp
#include "task.h"

void consume(Task* p, int t) { p->id = t; }
```

您在仓库的 `code/volumn_codes/ineffective-cpp/16-object-pool-overhead/` 目录里就能找到配套代码。`CMakeLists.txt` 里配好了 `ineffective` 和 `fixed` 两个程序，Linux 下还加了一个 `requests`。咱们也可以直接编译：

```bash
g++ -std=c++17 -O2 -pthread ineffective.cpp sink.cpp -o /tmp/pool_batch
/tmp/pool_batch
```

咱们让 4 个线程各借还 100 万次。标题里的四十八倍，就来自原来这轮的总耗时：

```text
T=4 N=1000000 each
new/delete:  6211 us
locked pool: 298265 us
local pool:  1686 us
```

您拿 298265 除以 6211，算出来的倍数差不多就是 48。可咱们凭什么知道，编译器真的给这 400 万个 `Task` 分配过内存呢？

## -O2 下编译器把 new/delete 删了

咱们一开始把 `consume` 写成 `__attribute__((noinline))` 放在同一个 `.cpp` 里，`-O2` 下测出的 `new/delete` 只有 200 微秒，咱们心里就觉得不对了。于是咱们用 Linux 的 `LD_PRELOAD` 预加载了一个自己写的库，拦下 `malloc` 的调用数了数。您猜探针数到了多少次？一共才 38 次，跟循环里的 400 万次差远了。

咱们加的 `noinline` 只是让 GCC 不把函数体嵌进调用处。`consume` 和调用它的函数还在同一个源文件里，GCC 还是看得见 `consume` 只写了一个没人再读的 `id`。这里的 `new Task()` 调用的是可替换的全局分配函数，C++14 就允许编译器省掉这个调用了。<RefLink :id="2" preview="C++14 草案 [expr.new] 第 10 段" /> 笔者把这段循环单独抽成一个函数，在 x86-64 上用 GCC 16.2.1 开了 `-O2` 一试，连循环都没了，整个函数体只剩下了一条返回指令 `ret`。

所以咱们才把 `consume` 挪到 `sink.cpp` 单独编译，用的命令里也没开链接期优化（LTO）。再看循环里的汇编，调用 `operator new` 的 `call _Znwm@PLT` 回来了。咱们把当时的两轮探针记录放在一起看，`consume` 和调用方写在同一个源文件里时只数到了 38 次 `malloc`，把 `consume` 单独编译后再跑一轮就数到了 4000038 次，正好差了 400 万次。您换了编译器或编译选项，也可以用 `objdump -dC /tmp/pool_batch` 看看循环里的调用还在不在。光看程序启动时的 `operator new`，咱们可分不出是不是给 `Task` 分配的。

## 慢在哪：一把锁，四个线程抢

原来的基准咱们跑了三遍。就看开头报的那一遍，直接 `new/delete` 的耗时还是线程本地池的 3.7 倍左右。两个池子复用的都是 `Task`，怎么换成共享的池子就慢了这么多？

咱们另跑了一轮，把线程数 `T` 改成了 1。没人抢锁的时候，带锁池用了约 2.2 万微秒，直接 `new/delete` 用了 6025 微秒，线程本地池用了 1693 微秒。等咱们把 `T` 依次改成 2、4、8，带锁池分别用了 195304、280138 和 756150 微秒。您得留意，每个线程跑的还是 100 万次，所以总工作量也跟着变了。可咱们从 1 个线程加到 2 个的时候，工作量只翻了一倍，耗时却涨到了将近 9 倍。

那 glibc 的 `malloc` 怎么办呢？咱们翻到 glibc 2.26 的发行说明，里面就提到了每个线程自己的缓存（tcache）。您要分配一小块内存，如果缓存里正好有合适的空闲块，取出来就行了，不必再去争用管理堆内存的分配区（arena）的锁。缓存空了，补充空闲块时就可能要拿锁了。<RefLink :id="3" preview="glibc 2.26 发行说明：访问线程缓存和补充缓存的区别" />

咱们另用 `-O0` 编了一份，跑的还是 4 个线程。原来的对照实验里，直接 `new/delete` 用了 8205 微秒。咱们把 `glibc.malloc.tcache_count` 设为 0，关掉了线程缓存，耗时就涨到了 28008 微秒。再把进程能用的分配区限制为一个，耗时就到了 307705 微秒，同一轮的带锁池用了 962281 微秒。您想在自己的机器上试一下，可以这么跑：<RefLink :id="4" preview="glibc 手册：tcache_count、tcache_max 和 arena_max" />

```bash
g++ -std=c++17 -O0 -pthread ineffective.cpp sink.cpp -o /tmp/pool_o0
/tmp/pool_o0
GLIBC_TUNABLES=glibc.malloc.tcache_count=0 /tmp/pool_o0
GLIBC_TUNABLES=glibc.malloc.tcache_count=0:glibc.malloc.arena_max=1 /tmp/pool_o0
```

## 一大批对象用完了，池里还留着多少？

您回头看一眼 `bench` 里的循环，每个线程刚拿到自己的 `Task`，写完 `id` 就还了。咱们就算把循环次数再添个零，4 个线程手上同时用着的也最多只有 4 个。那要是前面一下子用了几十万个，后面只剩下些小请求呢？

咱们在 `requests.cpp` 里让 4 个线程各拿 65536 个 `Task`。拿够了的线程得等一等，等大伙儿都拿齐了才能往回还。不然的话，共享池就能把刚还回来的对象交给别的线程，咱们也就凑不齐同时在用的 262144 个对象了。

等这一批都还完了，咱们再让每个线程各处理 1 万个小请求。每个请求要用到的 `Task` 有 32 个，每拿到一个就跟刚才一样调一次 `consume` 写入线程的编号，拿齐了再一起还。咱们用 `steady_clock` 从拿第一个之前量到还完最后一个。<RefLink :id="5" preview="C++17 草案：steady_clock 的时间不会倒退" /> 把 4 万次耗时从小到大排好了，您读到的第 20000 个数就是 p50，而第 39600 个就是 p99。

咱们给每种分配方式都单独开了一个进程，免得上一次跑出来的内存峰值还算在这一次头上。笔者用的是 Linux x86-64（WSL2）、GCC 16.2.1 和 glibc 2.44，下面是连跑三轮里的第一轮。

```bash
g++ -std=c++17 -O2 -pthread requests.cpp sink.cpp -o /tmp/pool_requests
/tmp/pool_requests direct
/tmp/pool_requests locked
/tmp/pool_requests local
```

```text
direct peak_KiB=26596 kept=0 kept_bytes=0 p50_ns=772 p99_ns=1612
locked peak_KiB=28220 kept=262144 kept_bytes=15728640 p50_ns=1869 p99_ns=174567
local peak_KiB=29532 kept=262144 kept_bytes=15728640 p50_ns=148 p99_ns=189
```

咱们从 `kept` 看起。小请求都做完了，直接 `delete` 的程序手里一个 `Task` 也没留，两个池子却各留了 262144 个。共享的空闲列表只数一次，线程本地的呢？咱们让每个线程在退出前数一数自己的列表，主线程再把四个数加起来就行了。要是等咱们 `join` 完了才去数，线程自己的列表也析构了。<RefLink :id="1" preview="线程退出时析构已构造的线程局部变量" />

您拿 262144 乘以 60，光这些对象就占了 15 MiB。可您再看 `peak_KiB`，带锁池比直接分配只高了 1624 KiB，线程本地池高了 2936 KiB。那 15 MiB 怎么没加上去？

因为咱们在直接分配的那一轮，也同时用过这 15 MiB 的对象。`peak_KiB` 读的是 Linux `getrusage(RUSAGE_SELF)` 报的 `ru_maxrss`，它记着整个进程的常驻内存（RSS）最高到过多少。<RefLink :id="6" preview="Linux getrusage(2)：ru_maxrss 以 KiB 计" /> 里面还有存指针的数组、计时样本和分配器占用的内存。咱们从这个峰值看不出归还以后 RSS 降了多少。就算您看到 `kept=0`，分配器也可能还留着已经释放的内存块。

再看请求等了多久。带锁池的 p50 从直接分配的 772 纳秒涨到 1869 纳秒，p99 却从 1612 纳秒涨到了 174567 纳秒。您数一下借还的次数，一个请求借了 32 次又还了 32 次，光是同一把锁就拿了 64 次。线程本地池的 p99 只有 189 纳秒，不过它也留着那 15 MiB。

咱们量的是大批对象归还以后的小请求，不含最初建池的时间，也没有网络和请求排队的时间。咱们读时钟也要花时间，线程什么时候能轮到 CPU，同样会影响量到的延迟。

::: warning 复用时，您还得看上一次写进了什么
咱们用 `new Task()` 得到的成员初值都是零，可您从池里再取出同一个对象时，上次写的值还在。<RefLink :id="7" preview="C++17 草案：空括号和值初始化" /> `consume` 只写了 `id`，所以这里没出问题。要是您的请求指望 `data` 一开始全是零，就得把清零的时间也算进去。这几行数里还包含了初始化工作量的差别，咱们不能全算到锁上。
:::

## 修法：这个 Task 用完就 delete

改完以后的 `fixed.cpp`，咱们把开头的注释和标准库头文件省了：

```cpp
#include "task.h"

int main() {
    constexpr int T = 4, N = 1000000;
    std::vector<std::thread> ts;
    auto t0 = std::chrono::steady_clock::now();
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([t] {
            for (int i = 0; i < N; ++i) {
                Task* p = new Task();
                consume(p, t);
                delete p;
            }
        });
    }
    for (auto& th : ts) th.join();
    auto t1 = std::chrono::steady_clock::now();
    std::printf("T=%d N=%d each\n", T, N);
    std::printf("new/delete: %lld us\n", static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}
```

咱们把 `fixed.cpp` 和 `sink.cpp` 一起编译，原来跑出来的结果是 `new/delete: 6439 us`。这里又回到了开头那 4 个线程各做 100 万次的循环，量的还是整批耗时。

笔者在这里就把共享池去掉了，改回了直接 `new/delete` 的写法。如果您量过自己程序的请求延迟，觉得线程本地池省下的时间值得，还得看看您的工作线程要跑多久。要是咱们让线程一直跑下去，哪怕后面的请求每次只用 32 个对象，每个线程也会留着当初借来的 65536 个。您可以给每个空闲列表设个上限，满了就把多出来的对象 `delete` 掉。等您用同一批请求跑完了，咱们再看 `kept` 就知道少留了多少个对象。

## 原来的写法什么时候还能用

您要是构造一个对象得做不少事，而复用时只要改几个字段，笔者倒是建议您试试对象池。要是几个线程用量最大的时间刚好错开，咱们还可以试试共享池。一个线程还回来的对象，别的线程就能接着用。前面的实验里咱们特意让大伙儿同时拿齐，所以没测到错开时的效果。

至于多大的对象就该用池，咱们可不能拿 1 KiB 画条线。您看 glibc 2.42 的手册，`tcache_max` 一节写了 64 位系统上默认是 1032 字节。再翻到同版源码的 `do_set_tcache_max`，如果您设的值超过了小块范围，它还会查大块对应的缓存分组。<RefLink :id="4" preview="glibc 2.42 手册的默认值" /><RefLink :id="8" preview="glibc 2.42 源码：设置 tcache_max 时也检查大块分组" /> 所以还得看您用的分配器版本和配置。要是换到了用自定义分配器的嵌入式平台，咱们就拿那里的实际请求重新量。

::: details 咱们对照一下原文
glibc 2.26 的发行说明里，咱们能看到补充缓存时对锁的要求。<RefLink :id="3" preview="glibc 2.26 NEWS" />

```text
Refilling an empty cache requires locking the underlying arena.
```

您再看 Linux 手册对 `ru_maxrss` 的说明，里面也写明了单位是 KiB。<RefLink :id="6" preview="Linux getrusage(2)" />

```text
This is the maximum resident set size used (in KiB).
```

:::

## 参考

<ReferenceCard>
  <ReferenceItem :id="1" title="C++17 草案 N4659：Thread storage duration" url="https://timsong-cpp.github.io/cppwp/n4659/basic.stc.thread" />
  <ReferenceItem :id="2" title="C++14 草案 N4140：New" url="https://timsong-cpp.github.io/cppwp/n4140/expr.new#10" />
  <ReferenceItem :id="3" title="glibc 2.26：NEWS" url="https://raw.githubusercontent.com/bminor/glibc/glibc-2.26/NEWS" />
  <ReferenceItem :id="4" title="glibc 2.42：Memory Allocation Tunables" url="https://sourceware.org/glibc/manual/2.42/html_node/Memory-Allocation-Tunables.html" />
  <ReferenceItem :id="5" title="C++17 草案 N4659：Class steady_clock" url="https://timsong-cpp.github.io/cppwp/n4659/time.clock.steady" />
  <ReferenceItem :id="6" title="Linux 手册：getrusage(2)" url="https://man7.org/linux/man-pages/man2/getrusage.2.html" />
  <ReferenceItem :id="7" title="C++17 草案 N4659：Initializers" url="https://timsong-cpp.github.io/cppwp/n4659/dcl.init#8.2" />
  <ReferenceItem :id="8" title="glibc 2.42：malloc.c 中的 do_set_tcache_max" url="https://github.com/bminor/glibc/blob/glibc-2.42/malloc/malloc.c#L5588-L5611" />
</ReferenceCard>

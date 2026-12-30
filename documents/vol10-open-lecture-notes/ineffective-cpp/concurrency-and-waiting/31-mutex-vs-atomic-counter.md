---
title: "一个计数器，八个线程用 mutex 抢，换成 atomic 快 3.4 倍：核对结果，再比速度"
description: "八个线程各加一百万次，互斥量版和原子版都得到 800 万。前者三遍用时约 366 到 379 毫秒，后者约 91 到 107 毫秒，取各自第三遍的耗时比约为 3.4。另跑没有同步的版本，-O2 和 -O0 下的读数不同，TSan 报告了数据竞争。"
chapter: 16
order: 31
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - mutex
  - atomic
  - memory_order
  - 并发
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "没有任务的时候，工作线程还在 100% 占 CPU：忙等和条件变量的代价"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一个计数器，八个线程用 mutex 抢，换成 atomic 快 3.4 倍：核对结果，再比速度

这一篇是 Ineffective C++ 的第三十一案，排在并发与等待组的第四篇。您要把互斥量换成原子操作，得弄清楚原来的锁保护了什么。咱们只拿一个共享计数器做实验，等所有的线程结束以后核对总数，再比两种写法的速度。

## 一段看起来很合理的加锁

配套代码放在了 `code/volumn_codes/ineffective-cpp/31-mutex-vs-atomic-counter/`。您打开 `ineffective.cpp` 会看到注释里也写了耗时和倍数，跟本次测量的结果不同。咱们用下面三遍的实际输出做对照，开头 8 行注释和一个空行省了：

```cpp
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

long counter = 0;
std::mutex m;

int main() {
    constexpr int T = 8, N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&] {
            for (int i = 0; i < N; ++i) {
                std::lock_guard<std::mutex> lk(m);         // 每次 ++ 都拿锁放锁
                ++counter;
            }
        });
    }
    for (auto& th : ts) th.join();
    auto t1 = std::chrono::steady_clock::now();

    std::printf("mutex: %lld us, counter=%ld, correct=%s\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                counter, counter == static_cast<long>(T) * N ? "yes" : "NO");
    return 0;
}
```

咱们用 g++ 开 `-O2 -pthread`，分别编译了 `ineffective.cpp` 和 `fixed.cpp`。前者用互斥量保护的是自加操作，后者用的是原子加法。咱们各跑了三遍，下面贴的是互斥量版第三遍的输出：

```text
mutex: 366288 us, counter=8000000, correct=yes
```

八百万次加法用了约 366 毫秒，咱们核对过结果，确实是预期的总数。咱们另加 `-Wall -Wextra` 编译了两版，没收到编译器的警告。

## 核对结果

您要是只删掉循环里构造 `lock_guard` 的语句，就得到了咱们用来做反例的版本。八个线程各加了一百万次，都直接对共享的 `counter` 执行 `++`。咱们在 `-O0` 下跑了三遍，下面只保留了计数和核对结果，行首补了编译选项：

```text
不加锁 -O0: counter=2042972, correct=NO
不加锁 -O0: counter=1360134, correct=NO
不加锁 -O0: counter=1812264, correct=NO
```

咱们量到的三个数里，头一个略高于 800 万的四分之一，另外两次的结果还不到四分之一。普通的 `++counter` 要读出旧值再写回新值。您可以想想两个线程都读到相同旧值的情形，各自加一再写回就可能少算了一次。可一旦发生了数据竞争，C++ 就不再保证程序的行为，不能拿刚才的交错解释所有结果。

咱们再开 `-O2`。下面把原输出里的计数和核对结果放在耗时前面，行首同样标了编译选项：

```text
不加锁 -O2: counter=8000000, correct=yes, 328 us
不加锁 -O2: counter=8000000, correct=yes, 299 us
不加锁 -O2: counter=8000000, correct=yes, 377 us
```

这三遍碰巧都打印了 `correct=yes`，咱们只用了约 300 微秒就跑完了。您把反例用 `-O2 -pthread -S` 编成汇编，能在本机 GCC 生成的线程函数里找到 `addq $1000000, counter(%rip)`。咱们写的一百万次自加在这里合并成了一次内存加法，可这里的指令没有 `lock` 前缀，线程之间的竞争仍然存在。

咱们另加 `-fsanitize=thread` 重新编译运行，用的是检查数据竞争的 ThreadSanitizer（简称 TSan）。它报了两处 `data race`，读写都落在了全局 `counter` 上。

咱们要是只看 `-O2` 下打印的 800 万，约 300 微秒的结果反倒最吸引人。可这段代码连计数都没有可靠的保证，拿它来比较速度有什么用？咱们把它排除掉，接着比的是用互斥量保护的 `++counter` 和用原子操作完成的 `fetch_add`。

## mutex 慢在哪

在咱们这次用的 Linux 环境里，互斥量遇到争用的时候可能借助 `futex` 系统调用等待或唤醒线程。您可以用 `strace -c -f` 后接可执行文件名，看整个进程和工作线程的系统调用汇总。

咱们数到互斥量版调了 9192 次 `futex`，其中 2985 次记在了错误列。原子版也调了 7 次。光看汇总的数字，咱们没法知道每个错误的具体原因，也分不出哪些调用来自线程的启动和汇合。另看本机优化后的汇编，原子版循环里做加法的是 `lock addq`，执行它的时候不需要系统调用。

## 加法总数不变，换线程数再比

咱们把线程数改成 1、2、4、8、16，各跑了一遍。这里的变体把八百万次加法平分给各线程，所以总工作量没变。您要复现这个对照，可以在配套的两个程序里都把 `N` 的初值换成 `8000000 / T`，改了 `T` 就重新编译运行。表里的时间取整到毫秒，比值用原始的微秒数相除：

```text
线程数    mutex        atomic      mutex/atomic
  1      92   ms      31   ms       2.9x
  2     306   ms      79   ms       3.9x
  4     281   ms      85   ms       3.3x
  8     354   ms      98   ms       3.6x
 16     451   ms      97   ms       4.6x
```

咱们看 1 个线程的时候，互斥量版的耗时是原子版的 2.9 倍。这里没有别的线程来抢锁，不过每次循环仍然要拿锁和放锁。到了 2 个线程，咱们量到的比值变成了 3.9。您再往下看，线程更多的那档不一定用时更长。

您对照原子版的首尾两行，1 个线程用了 31 毫秒，16 个线程用了 97 毫秒。咱们让所有线程都改同一个计数器，这就是所谓的真共享。即使加法用的只是一条 `lock addq`，各个核也可能争用这个计数器所在的缓存行。

## memory_order 的影响

咱们把原子版 `fixed.cpp` 的线程数和每个线程的循环次数恢复成配套文件里的初值。`fetch_add` 的第二个参数指定内存序，决定这次更新对其他内存访问有什么顺序要求。默认的取值是 `memory_order_seq_cst`。

咱们另写的计时程序从命令行选取内存序，把选好的值作为运行时参数传进去。您不用找第三个源文件，直接在 `fixed.cpp` 的头文件列表里加上 `<string>`。咱们把入口改成 `int main(int argc, char** argv)`，在创建线程之前加上下面的选择逻辑：

```cpp
if (argc != 2) return 1;
std::string mode = argv[1];
std::memory_order order = std::memory_order_seq_cst;
if (mode == "acq_rel") order = std::memory_order_acq_rel;
if (mode == "relaxed") order = std::memory_order_relaxed;
```

咱们把循环里的加法改成 `counter.fetch_add(1, order)`。您编译好以后，分别传 `seq_cst`、`acq_rel` 和 `relaxed` 作为唯一的参数。原程序打印的前缀仍然是 `atomic`，下面咱们按传入的参数列出耗时：

```text
seq_cst     92 ms
acq_rel     95 ms
relaxed     83 ms（复核 82 ms）
```

跟默认的 `seq_cst` 相比，这次 `relaxed` 的耗时少了约 10%。咱们又把三种内存序分别写成编译期固定的参数，单独编译了三个小函数。您在本机的 x86 汇编里能看到，忽略返回值的三个 `fetch_add` 都用了 `lock addq`。这个对照不能证明内存序的语义一样，仅凭几次计时也判断不了差异的来源。咱们再看 cppreference 对 `relaxed` 的解释：

```text
Atomic operations tagged memory_order_relaxed are not synchronization operations; they do not impose an order among concurrent memory accesses. They only guarantee atomicity and modification order consistency.
```

咱们这里用 `relaxed` 仍能保证对这个计数器的原子更新，但不能靠它给别的内存访问建立同步关系。cppreference 也拿计数器举了例子，下面摘的是原句的开头：

```text
Typical use for relaxed memory ordering is incrementing counters
```

咱们只要最后的总数，每次 `fetch_add` 都是一次不可分割的读改写。等所有线程的 `join()` 成功返回，主线程再读结果就够了。要是您还打算用计数器通知别人去读另一份数据，就得让两边有合适的同步关系。比如用 `release` 发布的时候，配对的 `acquire` 操作还得读到相应的值。

## 修法：atomic

咱们从 `fixed.cpp` 摘出全局计数器和线程里的循环。开头的 3 行注释、一个空行、5 行头文件和 `main` 里的其余代码都省去了：

```cpp
std::atomic<long> counter{0};

for (int i = 0; i < N; ++i) {
    counter.fetch_add(1);                      // 原子加，不进内核
}
```

咱们回到配套程序原来的写法，三遍都得到了 800 万，打印的都是 `correct=yes`。下面把两个程序每次打印的微秒数并排列出来，方便您核算：

```text
             第一遍    第二遍    第三遍
mutex        379341    375179    366288
atomic       107215     91111    106497
```

原子版三遍的用时约为 91 到 107 毫秒。咱们把各自第三遍的微秒数相除，互斥量版耗时约为原子版的 3.4 倍。咱们从 cppreference 对 `std::atomic` 的说明里摘出前半句：

```text
If one thread writes to an atomic object while another thread reads from it, the behavior is well-defined
```

咱们这里还得看清楚 `fetch_add` 做了什么。它把读取旧值和加一写回合成了一次原子操作，两个线程就不会各自拿同一个旧值加一了。

## -O0 也一样

咱们把 `-O2` 换成 `-O0` 后各量了一遍。您回到列着两版各三遍耗时的微秒表，把每行的三个数分别排个序，拿排在中间的数作比较。互斥量版的中位数是 375179 微秒，未优化时用了约 401 毫秒，多用了约 7%。原子版的中位数是 106497 微秒，未优化时用了约 136 毫秒，多用了约 27%。您再对照前面没加锁的反例，开了 `-O2` 连打印的计数都变了，可程序里的数据竞争并没有消失。

## 原来的写法什么时候还能用

您要做的如果只是给一个计数器加一，咱们可以用 `fetch_add`。可要是您得检查几个变量再一起更新，哪怕每个变量单独读写都是原子的，也不保证别的线程看不到中间状态。这时候咱们可以用同一把互斥量保护整段操作。

## 参考

- [原子操作的顺序](https://eel.is/c++draft/atomics.order) 里可以核对咱们用到的原子读改写和同步条件。
- [线程汇合](https://eel.is/c++draft/thread.thread.member) 说明了工作线程结束和 `join()` 返回之间的同步关系。
- [std::memory_order](https://en.cppreference.com/w/cpp/atomic/memory_order) 的 `relaxed` 部分列出了计数器的用法。

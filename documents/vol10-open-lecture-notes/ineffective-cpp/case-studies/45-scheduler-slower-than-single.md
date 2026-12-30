---
title: "四个工作线程跑小任务，调度器比单线程慢四千倍吗？"
description: "把 10 万个小任务交给调度器，能用串行循环每次约 2 纳秒和整段时间平摊的 7 微秒估算一次通知吗？从串行 154 微秒和 4 线程 710 毫秒的旧记录里找出数据竞争，再检查每 1000 个任务提交一批时的 1.2 毫秒和约 8 倍为什么也不能采用。"
chapter: 16
order: 45
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - mutex
  - std_function
  - 并发
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一万个短任务，为什么每次开线程再 join 比直接算慢"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 四个工作线程跑小任务，调度器比单线程慢四千倍吗？

咱们把反复创建线程的写法换成了一组常驻的工作线程。只要您把任务交给队列，空闲的线程就能取出来做。可要是每个任务只算一个数的平方，再把算出的结果加起来，交给别人的工夫会不会比自己算还长？

## 一段看起来很合理的调度器

配套代码放在了 `code/volumn_codes/ineffective-cpp/45-scheduler-slower-than-single/`。咱们在 `ineffective.cpp` 里逐个提交任务，而 `fixed.cpp` 每次提交的是一批任务。下面摘的是逐项版的任务和队列定义，略去了文件头和入口函数。

::: warning 运行时请显式指定一个工作线程
两个程序默认的工作线程数都是四。您复现原程序时请给两版都传入 `1`，别让多个工作线程一起改下面的 `sink`。要是您想试四个工作线程，咱们还得在两份源码的副本里改一下 `sink` 的全局声明，后面有具体的改法。
:::

```cpp
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

volatile long long sink = 0;

void small_task(int i) { sink += static_cast<long long>(i) * i; }

struct Scheduler {
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::function<void()>> queue;
    bool stop = false;

    void submit(std::function<void()> f) {
        {
            std::lock_guard<std::mutex> lk(m);
            queue.push_back(std::move(f));
        }
        cv.notify_one();
    }
    void worker() {
        while (true) {
            std::function<void()> f;
            {
                std::unique_lock<std::mutex> lk(m);
                cv.wait(lk, [&] { return stop || !queue.empty(); });
                if (stop && queue.empty()) return;
                f = std::move(queue.front());
                queue.pop_front();
            }
            f();
        }
    }
};
```

您从 `submit` 跟到 `worker`，能看到队列的两个操作都用了互斥锁。可工作线程取走任务以后就解锁了，等它调用 `f()` 的时候，锁已经保护不到 `small_task` 里的累加了。

您看 `small_task` 里的加法。多个工作线程修改的是同一个非原子变量，队列锁没有规定这些更新的执行次序，`volatile` 也不提供线程间的同步。按 C++17 的[数据竞争规则](https://timsong-cpp.github.io/cppwp/n4659/intro.races#20)，发生数据竞争就有了未定义行为。

下面是咱们以前记下的几组读数，编译选项是 g++ 的 `-O2 -pthread`，每回处理的都是 10 万个任务。这是多次运行的摘记，咱们用它检查换算和计时范围。您不能把它当成一次运行的完整输出，更不能拿有竞争的结果来比速度。

```text
single thread:   154 us
scheduler T=4:   710109 us (4611x slower)
scheduler T=1:   10816 us (57x slower)
```

上面那回单线程花了 154 微秒，而 4 个工作线程记下的时间约为 710 毫秒。咱们把后者除以前者，算出的比值确实有四千多。可程序的共享写入有竞争，算式对了也不能采用这次计时。

您再看只有 1 个工作线程的那行。旧记录写了 57 倍，却没留下那一回的单线程读数。您拿前一轮的 154 微秒当分母，算出的比值却约为 70。咱们不能替它补一个分母。

## 7 微秒花在哪

咱们只复算逐项版旧摘记里四个工作线程那一组的数字。把 10 万个任务的总用时约 710 毫秒除以任务数，得到的每项用时约为 7 微秒。用同一组里的串行时间 154 微秒除以相同的任务数，取整后的每次循环用时约为 2 纳秒。您能把两个平均数相减，把差额都算成队列的开销吗？咱们看看从 `t2` 到 `t3` 实际计入了哪些操作：

- 提交时咱们用 `std::function` 保存可调用对象，在锁的保护下把它放进队列，解锁后再发出通知。
- 工作线程取得锁以后要检查等待的条件。队列里已有任务时，它就能取出队首的任务，解锁后执行。

您在 `ineffective.cpp` 里能找到这两次读钟的位置。`t2` 在创建工作线程的循环之后，`t3` 则要等全部线程的 `join` 返回才记录。提交的同时就可能有任务在执行，最后还计入了停止和等待线程退出的时间。咱们没给每个任务分别记下入队和完成的时刻，所以得不到单项延迟，更没法从总用时里分出单次加锁的成本。

就算只开了 1 个工作线程，咱们还有一条提交任务的线程，所以两边仍有可能争用队列锁。您用旧记录里的 10816 微秒除以 10 万项，算出的每项用时约为 108 纳秒。执行队列里的任务时只有工作线程在更新 `sink`。咱们把工作线程加到四个以后，它们改的还是同一个 `sink`，只是这时没有同步保证了。

## 追踪时间去哪了

咱们在 Linux x86_64 上用 GCC 16.2.1 重新编译了两份程序。您可以在配套目录里运行下面的命令，两个原程序的工作线程数都设为一：

```bash
g++ -std=c++17 -O2 -Wall -Wextra -pthread ineffective.cpp -o /tmp/one_by_one
g++ -std=c++17 -O2 -Wall -Wextra -pthread fixed.cpp -o /tmp/batched
/tmp/one_by_one 1
/tmp/batched 1
```

咱们把两次运行各自的串行时间放在对应的结果前面。下面摘的是这回的输出：

```text
single thread: 156 us
scheduler T=1: 154399 us (989.7x slower)
single thread:    360 us
batch T=1:       3419 us (9.50x)
```

请您留意，两回的串行用时都不一样。咱们能说两次运行里串行循环都更快，没法把两个倍数相除就算出锁争用的代价。

要是您想试多线程，请把 `ineffective.cpp` 的副本命名为 `one_local.cpp`，把 `fixed.cpp` 的副本命名为 `batch_local.cpp`。咱们只在副本里把 `sink` 的全局声明改成下面这样：

```cpp
thread_local volatile long long sink = 0;
```

咱们让每个线程只写自己的变量。这个实验观察的是调度过程，并没有把各个线程的结果合成一个总和。您要验证求和的正确性，还得另行保存各线程的结果，等它们退出了再合并核对。

您可以给副本生成的程序另取名字。下面的跟踪命令只运行改过声明的程序，每版都要试两种不同的线程数：

```bash
g++ -std=c++17 -O2 -Wall -Wextra -pthread one_local.cpp -o /tmp/one_local
g++ -std=c++17 -O2 -Wall -Wextra -pthread batch_local.cpp -o /tmp/batch_local
for app in /tmp/one_local /tmp/batch_local; do
    for threads in 1 4; do
        strace -f -c -e trace=futex "$app" "$threads"
    done
done
```

在咱们用的 Linux 上，`futex` 是协调等待和唤醒的一种系统调用。咱们另做了一轮跟踪，逐项版开一个工作线程时数到了 153 次调用，开四个的时候数到了 7979 次。批量版的两次计数都是 2。程序的启动和收尾也在跟踪范围内，您不能把这些次数逐一分给 `notify_one` 或 `wait`。那批量版是怎么减少队列操作的呢？

## 一次向队列里放一批任务

咱们把 `fixed.cpp` 里的 `BatchScheduler` 和 `main` 中的提交循环放在一起。`s` 是 `main` 里的调度器对象，`N` 表示任务的总数，`B` 是每批的任务数。您看工作线程的外层循环，它拿锁时取走的是一批任务。等到内层循环逐个执行任务的时候，队列锁已经放开了。

下面摘录的后半段是提交方的代码。咱们在外层循环里调用了 `s.submit_batch`，给队列加锁的地方就在这个函数里：

```cpp
struct BatchScheduler {
    std::mutex m;
    std::deque<std::vector<std::function<void()>>> queue;

    void submit_batch(std::vector<std::function<void()>> batch) {
        std::lock_guard<std::mutex> lk(m);
        queue.push_back(std::move(batch));
    }
    void worker() {
        while (true) {
            std::vector<std::function<void()>> batch;
            {
                std::lock_guard<std::mutex> lk(m);
                if (queue.empty()) return;
                batch = std::move(queue.front());
                queue.pop_front();
            }
            for (auto& f : batch) f();
        }
    }
};

// 1000 个一批提交
for (int b = 0; b < N; b += B) {
    std::vector<std::function<void()>> batch;
    batch.reserve(B);
    for (int i = b; i < b + B && i < N; ++i) batch.emplace_back([i] { small_task(i); });
    s.submit_batch(std::move(batch));
}
```

咱们把 1000 个任务放进一个向量，提交时的加锁次数就从 10 万次降到了 100 次。工作线程取批次和检查空队列时的锁还要另算。

您再看 `fixed.cpp`，它的 `t2` 在组批之前，全部批次入队后才创建了工作线程，`t3` 同样在 `join` 的后面。这个区间里多算了线程创建的时间，提交与执行的时间也不再重叠。下面仍是共享累加器的旧摘记，不能作为批量版的有效基准：

```text
single thread:  137 us
batch T=4:      1195 us (8.72x)
```

用这组摘记的两行相除，咱们能复算出约 8.7 倍。可您即使修好了程序，也得重新测量程序的用时，原来的读数不能沿用。

## 哪些时间能摊到任务上

咱们只复算上面那组有数据竞争的旧读数。把全部批次的总时间除以任务总数，算出来的每项约 12 纳秒也包括执行任务的时间。您不能把它当成队列管理的开销，更不能用它代替修复以后的计时。

您要单独观察批次大小的影响，咱们可以把两版的计时起点放在相同的位置，让提交任务的线程和取任务的工作线程都按同一顺序启动。随后只改每次入队的任务数，核对各轮的结果再重复计时。

## 关掉优化能消除数据竞争吗

咱们把两个原程序的编译选项从 `-O2` 换成 `-O0`，仍然只开了一个工作线程。逐项版的串行循环和调度过程分别用了 580 和 898335 微秒，批量版的两项读数是 644 和 16436 微秒。您换了优化选项，线程之间的同步条件并没有改变。

## 什么时候值得用常驻的工作线程

要是咱们手里有 100 个相互独立的请求，每个请求都把结果写到自己的位置，就可以用 4 个工作线程和串行的写法做一次对照。能不能达到 4 倍的速度，还得看每次请求占用的资源。您可以把每批的请求数从 100 改到 10，再试试逐项提交的用时。前面逐项版旧记录换算出的 2 纳秒和 7 微秒，不能替咱们决定用多大的批次。

## 参考

- [C++17 草案：条件变量与谓词等待](https://timsong-cpp.github.io/cppwp/n4659/thread.condition.condvar#15)，核对等待条件何时成立，工作线程何时需要阻塞。
- [C++17 草案：std::function 的构造](https://timsong-cpp.github.io/cppwp/n4659/func.wrap.func.con#10)，查可调用对象的保存方式。咱们不能从平均 7 微秒推出每次构造都要分配内存。

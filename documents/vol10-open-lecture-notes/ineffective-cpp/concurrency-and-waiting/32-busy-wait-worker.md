---
title: "没有任务的时候，工作线程还在 100% 占 CPU：忙等和条件变量的代价"
description: "工作线程空等了 2 秒，进程累计用户态 CPU 时间约为 2 秒。换成条件变量，同样等 2 秒，一次读数只有 1 毫秒。把进程限制在 2 个逻辑处理器上，主线程的计算耗时在忙等时变成了基线的 2.57 倍。"
chapter: 16
order: 32
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - mutex
  - 并发
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "四个线程读同一份配置：各自打开文件，还需要互斥锁吗"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 没有任务的时候，工作线程还在 100% 占 CPU：忙等和条件变量的代价

咱们起了一个工作线程，故意让它空等了几秒。您要是看到它占满了一个核，会去查哪个任务跑得这么久？这回咱们连任务都没放进去，得看它发现没有任务以后做了什么。

## 一段看起来很合理的轮询

配套代码放在了 `code/volumn_codes/ineffective-cpp/32-busy-wait-worker/`。咱们从 `ineffective.cpp` 里省去开头的 8 行注释和一个空行。您顺着 `while` 循环走一圈，看看没任务的时候线程会停在哪里：

```cpp
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

#ifdef __linux__
#include <sys/resource.h>
#include <sys/time.h>
#endif

std::atomic<bool> stop{false};
std::atomic<int> tasks{0};

void spin_worker() {
    while (!stop.load(std::memory_order_relaxed)) {     // 没任务也一直转
        if (tasks.load() > 0) tasks--;
    }
}

int main() {
    constexpr int SEC = 2;
    auto t0 = std::chrono::steady_clock::now();
    std::thread t(spin_worker);
    std::this_thread::sleep_for(std::chrono::seconds(SEC));
    stop = true;
    t.join();
    auto t1 = std::chrono::steady_clock::now();

    long long wall = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
#ifdef __linux__
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    long long cpu_ms = ru.ru_utime.tv_sec * 1000 + ru.ru_utime.tv_usec / 1000;
    std::printf("spin worker: thread CPU %lld ms in %lld ms wall (%.0f%%)\n", cpu_ms, wall,
                100.0 * cpu_ms / wall);
#else
    std::printf("spin worker: wall %lld ms (CPU time needs Linux)\n", wall);
#endif
    return 0;
}
```

咱们在 Linux 上给 g++ 加了 `-O2 -pthread` 编译，随后把程序跑了三遍。头一遍的输出是：

```text
spin worker: thread CPU 1991 ms in 2000 ms wall (100%)
```

您看实际过去了 2 秒，程序报出的 CPU 时间是 1991 毫秒。虽然输出里写的是 `thread CPU`，咱们传给 `getrusage` 的却是 `RUSAGE_SELF`，代码取的 `ru_utime` 是整个进程的累计用户态时间。程序只在 `join` 后读了一次，连启动时的开销也算进去了。您在其他平台运行配套程序，看到的只有实际经过的时间。

那究竟是哪条线程在跑？咱们另做了一次测量，分别读各线程的 `/proc/self/task/<tid>/stat`。加上内核态的时间以后，工作线程用了 1990 毫秒，主线程的读数是 0 毫秒，而进程合计是 1999 毫秒。您在统计文件里读到的 `utime` 是用户态时间，而 `stime` 是内核态时间。两项的单位都是时钟滴答。咱们把它们的和除以每秒的滴答数，得到的就是秒数。每秒的滴答数可以用 `sysconf(_SC_CLK_TCK)` 查到。各个线程的取样时刻和时钟精度都影响读数，所以零毫秒不表示没执行过指令，两个线程的读数也未必恰好加到进程总量。咱们编译时还开了 `-Wall -Wextra`，没有收到有关空转的警告。

## 四种等任务的写法

咱们把工作循环换成下面四种写法，每一种都另跑了 2 秒。您要复测表里的百分比，得在工作线程退出前按上面的方法读出它的 CPU 时间，再除以实际经过的时间。配套原程序只读进程的用户态时间，直接改循环并不能得到表里的统计量：

```text
写法                                        CPU 占用
(a) while (!stop) {}                         99.5%
(b) while (!stop) { if (tasks.load()) ... }  99.5%
(c) while (!stop) { this_thread::yield(); }  99.5%
(d) while (!stop) { sleep_for(1ms); }       1.0%
```

您对照表里的 (a) 和 (b)，多读了一次原子变量以后，线程仍在不停地跑。可到了 (c)，咱们明明调了 `yield`，占用怎么还没降下来？cppreference 给的解释是：

```text
Provides a hint to the implementation to reschedule the execution of threads, allowing other threads to run.
```

`yield` 给调度器的是一个重新调度的提示。就算咱们愿意让别的线程运行，调度器也可能马上又选中咱们的线程。这次咱们量到的占用仍是 99.5%。

您再看 (d)，每轮睡 1 毫秒的写法把占用降到了 1%。可要是线程刚睡下就来了任务，得等下一轮才有机会发现它了。咱们设的 1 毫秒是请求的睡眠时间，实际醒来的时间还可能更晚。

要是派任务的人能通知咱们，工作线程就不用隔一段时间回来查一次了。

## 修法：条件变量

咱们在 `fixed.cpp` 里找找 `wait`。下面略去了文件头的 3 行注释、空行、平台判断和 8 条头文件包含指令，只摘出了共享变量和工作函数：

```cpp
std::mutex m;
std::condition_variable cv;
int pending = 0;
bool stop = false;

void cv_worker() {
    std::unique_lock<std::mutex> lk(m);
    while (!stop) {
        cv.wait(lk, [] { return stop || pending > 0; });    // 没任务就睡
        while (pending > 0) --pending;
    }
}
```

咱们拿到锁以后，`cv.wait` 检查的谓词就是 `stop || pending > 0`。条件不成立的时候，解锁和进入等待就是一个不可分割的操作。有时工作线程没收到相应的通知也会醒来，咱们把它叫作虚假唤醒。无论是哪种原因唤醒了工作线程，它都得重新拿锁并检查刚才的条件。

咱们把条件变量版跑了三遍，其中一回进程的累计用户态时间只有 1 毫秒。和实际过去的 2 秒相比，按整数百分比显示的结果是 0%。

您还可以对照 cppreference 的说明，在下面这句里找找另一个线程要做的两件事：

```text
std::condition_variable is a synchronization primitive used with a std::mutex to block one or more threads until another thread both modifies a shared variable (the condition) and notifies the std::condition_variable.
```

在 `fixed.cpp` 的 `main` 里，咱们让主线程拿着同一把互斥锁把 `stop` 改为真，退出加锁的作用域以后再调用 `notify_one`。工作线程重新拿到了锁，就能看到主线程改过的值了。

## 要量唤醒延迟，还缺什么

空等时省下了 CPU 时间，任务来了要等多久呢？您往回看两个程序的 `main`，它们只发出了停止请求，并没有记录任务到达和开始处理的时刻。所以咱们不能从前面的占用率算出响应时间。

您要量条件变量版从任务到达到开始处理的时间，咱们可以持有同一把锁写入时间戳和任务状态，让工作线程在重新拿到锁的时候读取它们。每轮还得等工作线程确认读完了，才能让提交方覆盖上次的时间戳。您只在两轮之间睡上一会儿，保证不了读写的顺序。这样量到的时间还包括重新取得锁的等待，不能全算成唤醒本身的开销。

## 多核下的影响，看核够不够

咱们另写了一个 Linux 对照程序。每轮都让主线程单独跑一遍同样的计算，记下没有工作线程时的基线。随后咱们启动 4 个工作线程，让它们分别按本轮选定的方式等待任务。主线程调用了 `sleep_for` 请求睡眠 100 毫秒，醒来以后咱们才开始第二次计时，重复的仍是同一个整数运算循环，一共迭代了 3 亿次。每轮迭代都做了多步运算。咱们没把睡眠时间算进去，也不能靠这段等待保证工作线程都已经准备好了。

要限制能用的逻辑处理器，咱们在创建线程前用 `sched_setaffinity` 设置处理器亲和性。您读下面的记录时，每一格都从本轮基线读到有工作线程时的用时。用的单位是毫秒，量的是主线程计算实际经过的时间。配套的两个空等程序不含这个计算循环。

```text
可用逻辑处理器       4 个忙等线程       4 个条件变量线程
20 个，不另限制       494 → 485          487 → 483
限 2 个               488 → 1252         486 → 490
```

咱们在有 20 个逻辑处理器的环境里跑，主线程旁边多了 4 个忙等线程，表里看不出主线程的计算有明显变慢。

可是咱们把进程限到 2 个逻辑处理器以后，4 个忙等线程和主线程就得轮流用这 2 个处理器了。咱们把忙等时的用时除以同轮基线，得到的是 2.57 倍。换成了条件变量以后，两种环境下的用时都约为各自基线的 1.0 倍。

## -O0 也一样

咱们用 `-O0` 再编一遍，和前面 `-O2` 的运行结果作个对照。忙等版进程的累计用户态 CPU 时间是 1990 毫秒，读到的占比仍是 100%，而条件变量版只有 1 毫秒。

## 原来的写法什么时候还能用

如果咱们等的是另一个核上几条指令就能做完的操作，您可以试试短暂自旋，也就是原地检查几次。您还得考虑对方有没有机会运行。可任务队列空了以后可能很久都没动静，咱们会让工作线程阻塞，等派任务的人通知。

要是您只能靠定时读寄存器来查硬件状态，您就得按设备的要求选择轮询间隔。前面的 `yield` 实验也提醒咱们，调了它也不保证线程会睡上一段时间。

## 参考

- [std::condition_variable](https://en.cppreference.com/w/cpp/thread/condition_variable)，对照修改共享变量和通知等待线程的步骤。
- [std::this_thread::yield](https://en.cppreference.com/w/cpp/thread/yield)，核对调度提示的作用，看看为什么 (c) 的占用仍接近 100%。

---
title: "四个线程读同一份配置：各自打开文件，还需要互斥锁吗"
description: "读配置期间文件不变，每次调用单独打开输入流。4 个线程各读 500 次，每次额外模拟 200 微秒等待。第三遍持锁与不加锁的平均调用时间分别是 938 和 274 微秒，整批墙钟时间之比约为 4.2。"
chapter: 16
order: 30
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
  - "四个线程排成一条队：持锁等待 IO 花了多少时间"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 四个线程读同一份配置：各自打开文件，还需要互斥锁吗

这一篇是 Ineffective C++ 的第三十案，排在并发与等待组的第三篇。您要是让几个线程读同一个文件，得分清楚共享的是文件内容，还是同一个有读写位置的流对象。咱们在这里让每次调用都单独打开文件，读的过程中没有人改它。

## 一段看起来很合理的加锁

配套代码放在了 `code/volumn_codes/ineffective-cpp/30-read-file-under-mutex/`。咱们的程序在启动线程前会重写当前目录里的 `cfg.bin`，请您在空的临时目录中运行，别覆盖了同名文件。下面是 `ineffective.cpp` 省去开头 8 行注释和一个空行后的内容：

```cpp
#include <chrono>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

std::mutex file_mutex;

void write_file() {
    std::ofstream f("cfg.bin", std::ios::binary);
    char buf[4096] = {};
    f.write(buf, 4096);
}

std::string read_locked() {
    std::lock_guard<std::mutex> lk(file_mutex);          // 整个读过程在锁里
    std::ifstream f("cfg.bin", std::ios::binary);
    std::string s(4096, '\0');
    f.read(&s[0], 4096);
    std::this_thread::sleep_for(std::chrono::microseconds(200));   // 模拟磁盘延迟
    return s;
}

int main() {
    write_file();
    constexpr int T = 4, N = 500;
    std::vector<std::thread> ts;
    std::vector<long long> waits(T, 0);

    auto t0 = std::chrono::steady_clock::now();
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&, t] {
            long long w = 0;
            for (int i = 0; i < N; ++i) {
                auto s = std::chrono::steady_clock::now();
                read_locked();
                w += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - s).count();
            }
            waits[t] = w;
        });
    }
    for (auto& th : ts) th.join();
    auto t1 = std::chrono::steady_clock::now();

    long long total = 0;
    for (auto w : waits) total += w;
    std::printf("locked: wall %lld us, avg per read %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                total / (T * N));
    return 0;
}
```

咱们用 g++ 开 `-O2 -pthread` 分别编译 `ineffective.cpp` 和 `fixed.cpp`，各跑了三遍。下面贴的是持锁版第三遍的输出：

```text
locked: wall 588814 us, avg per read 938 us
```

咱们开了四个线程，每个线程读了 500 次。`wall` 是从启动线程到全部汇合的总时间，咱们这次量到约 589 毫秒。`avg per read` 则是把每次调用各自花的时间加起来再除以总次数，算出来的均值是 938 微秒。这里包括等锁、打开文件、读取和额外模拟的 200 微秒等待。您只看这一行，还分不出等锁用了多久。咱们另加 `-Wall -Wextra` 编译了两版，没有收到编译器的警告。

## 等锁的时间

咱们另加了计时点，记录了构造 `lock_guard` 之前、拿到锁之后和模拟等待结束的时刻。把各个线程的时间加起来，等锁用了约 1293 毫秒，持锁用了约 559 毫秒，前者是后者的 2.31 倍。这里没把流对象析构和解锁的时间算进持锁区间。

咱们把每个线程的等锁时间除以它自己的持锁时间。比值最小的线程，等锁也比持锁多花了约 36% 的时间。比值最大的线程，等锁时间约为持锁时间的 3.13 倍。程序按线程编号打印了结果，您不能从打印顺序推断谁最早拿到锁。算上那段请求休眠 200 微秒的代码，平均每次的持锁时间约为 280 微秒。

## 只读文件不加锁安全吗

咱们每次都在函数里新建一个 `ifstream`，文件位置和缓冲区各管各的。您要是换成几个线程共用同一个流对象，读操作也会改流的内部状态，就得协调对同一个流的访问。

您翻到 man7.org 的 `read(2)` 手册，能在 `BUGS` 一节看到 POSIX.1-2008 对常规文件操作的要求。假如几个调用共用一次打开文件得到的读写位置，就有了并发更新文件位置的问题。Linux 3.14 修复了这里的偏移更新问题。咱们在这里分别打开文件，各次调用有自己的文件位置。

`pthreads(7)` 在介绍 POSIX.1-2008 的线程安全要求时列了不少例外，列出的函数里有 `readdir`，却没有咱们这里讨论的 `read`。可您即使调用的是线程安全的函数，也得检查实际读到的字节数。

咱们另开 8 个线程，每个线程单独打开这个不再改动的文件读 10000 次。咱们核对了 80000 次读取，内容错误的有 0 次，短读的有 0 次，打开失败的也是 0 次。这里的短读指读到的字节少于请求的字节。

咱们又让一个写线程反复截断文件，交替写入两份不同的内容，另外 3 个线程不停地读。第一轮记到了 88799 次短读。另跑一轮才细分 `gcount()`（上次读到的字节数），那次出现了 95800 次短读，读到的都是 0 字节。在截断文件和写入新内容的间隙，读线程就可能看到 0 字节的文件。两次实验中读满 4096 字节却混着两种内容的记录都是 0 次，这可保证不了下次也读得完整。

## 修法：锁挪走

咱们只摘 `fixed.cpp` 里的读取函数。开头的 3 行注释、一个空行和 6 行头文件，以及 `write_file` 和 `main` 都省去了：

```cpp
std::string read_unlocked() {
    std::ifstream f("cfg.bin", std::ios::binary);
    std::string s(4096, '\0');
    f.read(&s[0], 4096);
    std::this_thread::sleep_for(std::chrono::microseconds(200));
    return s;
}
```

`fixed.cpp` 打印的 `unlocked` 指的是不加锁的读文件版本。咱们也取它的第三遍，跟持锁版的第三遍比。整批任务用了约 139 毫秒，两个版本的墙钟时间之比约为 4.2。平均一次调用用了 274 微秒，跟持锁时的均值相差 664 微秒。您别把这个差额全算成等锁时间，咱们前面在拿锁前后分别读时钟，量到的才是那次实验里的等待时间。

如果咱们还得维护一个共享的请求计数器，可以单独用锁保护这个 `int` 的更新。咱们把文件读取留在锁外，另跑这个版本用了约 144 毫秒，跟 `unlocked` 版的耗时是同一个量级。

## 模拟等待拉长后，多花了多少时间

咱们把 `sleep_for` 请求的延迟从 0 改到 1000 微秒，每档咱们各跑一次。下表的耗时按毫秒近似显示，比值和绝对差都用原始的微秒数来算：

```text
模拟延迟    持锁读      不加锁      耗时比    绝对差
   0 us     8.5 ms      1.6 ms      5.15x    6.8 ms
  50 us     258 ms      60 ms       4.3x     198 ms
 200 us     602 ms     139 ms       4.3x     463 ms
1000 us    2361 ms     581 ms       4.1x    1780 ms
```

您看不加延迟的一档，两个版本的耗时比甚至超过了 4。咱们比较的是两种实现，拿锁和排队的代价也变了，所以不能拿线程数当这个比值的硬上限。加了模拟延迟的几档，比值倒是接近四。可咱们从 0 微秒调到 1000 微秒时，绝对差从约 7 毫秒涨到了约 1780 毫秒。

## -O0 也一样

咱们把 `-O2` 换成 `-O0`，持锁读花了约 599 毫秒，不加锁花了约 150 毫秒。换了编译选项，锁里的模拟等待还是会让其他线程排队。

## 原来的写法什么时候还能用

您要是保证读取期间文件不变，每次调用又有自己的流和缓冲区，就可以像咱们这里一样去掉外层的互斥量。要是文件还会被别的线程更新，光给写线程加锁可拦不住同时读取的线程。咱们可以让读写双方都遵守同一套同步办法。要是您改成只读缓存，也得保证初始化的结果对读线程可见，读的过程中还不能改动或销毁缓存。

## 参考

- [C++ 输入输出流的线程安全要求](https://eel.is/c++draft/iostreams.threadsafety) 说明了多个线程共用流对象的风险，咱们这里每次调用都新建了输入流。
- [read(2) 的 Linux 手册](https://man7.org/linux/man-pages/man2/read.2.html) 里可以查到短读的条件，您还可以对照 `BUGS` 一节里的文件偏移问题。

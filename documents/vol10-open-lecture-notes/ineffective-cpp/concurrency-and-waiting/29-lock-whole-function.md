---
title: "四个线程排成一条队：持锁等待 IO 花了多少时间"
description: "四个线程各执行一万次，用 sleep_for 模拟 50 微秒的 IO 等待。锁住整轮操作，4 个线程约需 4.8 秒。把等待移出临界区，只同步累加，约需 1.1 秒，首遍耗时比约为 4.3。"
chapter: 16
order: 29
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - mutex
  - atomic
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

# 四个线程排成一条队：持锁等待 IO 花了多少时间

咱们这一篇讲 Ineffective C++ 的第二十九案，排在并发与等待组的第二篇。您给共享变量加了锁，怎么连每个线程自己等 IO 的时间也算进去了？

## 一段看起来很合理的加锁

咱们要看的代码在 `code/volumn_codes/ineffective-cpp/29-lock-whole-function/`。源码注释给 `compute` 估了 10 微秒，`io_wait` 里咱们用 `sleep_for` 请求休眠 50 微秒来模拟 IO。四个线程各跑了一万次，每轮的计算、累加和等待都在锁里。下面是 `ineffective.cpp` 省去开头 8 行注释和一个空行后的内容：

```cpp
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

volatile long long sink = 0;

long long compute(int i) {
    long long s = 0;
    for (int k = 0; k < 3000; ++k) s += static_cast<long long>(k) * i;
    return s;
}
void io_wait() {
    std::this_thread::sleep_for(std::chrono::microseconds(50));
}

int main() {
    constexpr int T = 4, N = 10000;
    std::mutex m;

    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&] {
            for (int i = 0; i < N; ++i) {
                std::lock_guard<std::mutex> lk(m);         // 整个函数体都在锁里
                sink += compute(i);
                io_wait();                                  // 等 IO 也占着锁
            }
        });
    }
    for (auto& th : ts) th.join();
    auto t1 = std::chrono::steady_clock::now();

    std::printf("lock whole function: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}
```

您在配套目录用 `g++ -O2 -pthread` 分别编译 `ineffective.cpp` 和 `fixed.cpp`，运行的时候都不用传参数。咱们各跑了三遍。下面是原版头一遍的输出，`lock whole function` 是程序给这一版起的名字。您对照代码看，锁的范围是一次循环，线程下一轮又得重新拿锁了。

```text
lock whole function: 4842141 us
```

四个线程跑了约 4.8 秒。咱们另外开了 `-Wall -Wextra` 复编两个程序，都没收到编译器的警告。

## 锁里发生了什么

cppreference 对 `std::mutex` 和 `lock_guard` 的原文，咱们复制过来看：

```text
std::mutex: The mutex class is a synchronization primitive that can be used to protect shared data from being simultaneously accessed by multiple threads.

lock_guard: The class lock_guard is a mutex wrapper that provides a convenient RAII-style mechanism for owning a mutex for the duration of a scoped block.
```

引文里的 RAII 在这里就是让局部对象管锁。咱们把 `lock_guard` 放在循环体的开头，构造时它拿到了互斥量，离开本轮的作用域时析构解锁。咱们要保护的是共享的累加器 `sink`，它把各个线程算出的结果加在一起。`compute` 和 `io_wait` 都不用改它的值，可您顺着 `lk` 往下读，直到 `io_wait()` 返回都没见到结束作用域的右花括号。

咱们要是照注释里的 10 微秒加上请求休眠的 50 微秒，得到的是每次约 60 微秒的估算。可计算到底用了多久没单独量过，休眠也可能比请求的时间长。

咱们另外在拿锁前、拿到锁后和等待结束时各读一次时钟。前两个时刻的差是等锁时间的估计值，后两个时刻的差是持锁时间的估计值。四个线程各做了一万次，从启动到全部结束的实际时间（墙钟时间）约为 4.84 秒。累计持锁的时间约为 4.50 秒，占了墙钟时间的 93% 左右，平均每次的持锁时间约为 112 微秒。

咱们再把各线程等锁的时间相加，得到了 13.38 秒的总等待时间，摊到每次的等待约为 334 微秒。您看，累计等待是累计持锁的 2.97 倍。几个线程等锁的时间可以重叠，所以加起来比墙钟时间还长。

## 每个线程都做一万次，增加线程会怎样

咱们把配套代码里的线程数分别改成 1、2、4、8，每个线程的循环次数保持不变。下面把测得的微秒换成了秒：

```text
线程数    整轮持锁的总时间
  1        1.14 s
  2        2.40 s
  4        4.82 s
  8        9.67 s
```

您看表里的总时间，线程数翻了一倍，耗时也大致跟着翻倍了。可咱们给每个线程都分了一万次循环，四个线程做的活本来就是一个线程的四倍。要看并行省了多少时间，咱们得把总工作量也算进去。

## 修法：只同步共享状态的更新

咱们从 `fixed.cpp` 摘出全局计数器和工作线程里的循环。开头的 3 行注释、一个空行、5 行头文件，还有计算、等待函数和 `main` 的其余部分都省去了：

```cpp
std::atomic<long long> sink{0};

for (int i = 0; i < N; ++i) {
    long long s = compute(i);                   // 计算在锁外
    io_wait();                                  // IO 在锁外
    sink += s;                                  // 只有共享状态那一下是原子的
}
```

咱们换成 `std::atomic<long long>` 存 `sink`，用原子的 `+=` 把结果加进去。操作的次序也变了，您看原来是更新完再等，现在是等完了再更新。咱们只关心所有线程结束后的总和，等待又不依赖中间的结果，所以可以这样换。要是 IO 之前必须让别的线程看到更新，您就得保留原来的顺序。

咱们跑了三遍，量到的耗时在 1.12 秒上下。两版都取头一遍的结果，整轮持锁的耗时约为原子版的 4.3 倍。现在各个线程的等待可以重叠了。配套程序只打印了时间，您要核对总和，可以在所有的 `join()` 返回后再打印 `sink`，原子版读的是 `sink.load()`。

到底是换了原子操作省时间，还是把等待移出去省时间？咱们另写了个对照，把 `sink` 改成了普通整数，等完了再用 `lock_guard` 单独保护 `sink += s`。只在累加时拿锁的版本用了约 1.12 秒，比同一轮的原子版少用了约 0.3%。只凭这个差值判断不了哪种更新更快，可您跟整轮持锁的版本一比，就能看出等待放在哪儿的影响大得多。

## 改变模拟等待时间

咱们把 `io_wait` 里请求的时间从 25 微秒改到 100 微秒。每档咱们都把整轮持锁版和原子版各跑一次。表里的秒数做了舍入，加速比用舍入前的时间相除：

```text
请求休眠   整轮持锁    等待后原子累加    耗时比
 25 us      3.83 s       0.87 s           4.41x
 50 us      4.8 s        1.1 s            4.26x
 75 us      5.91 s       1.38 s           4.28x
100 us      6.98 s       1.65 s           4.23x
```

咱们量到的比值都在 4 附近。整轮持锁的时候，只有拿到锁的线程能执行那段计算和等待。等待移到了锁外以后，几个线程就可以同时等了。调度和拿锁也有各自的开销，所以您不会每次都量到恰好等于线程数的比值。

咱们还试过等待时间为 0 的一档，那次咱们直接跳过休眠，两版都只用了毫秒量级的时间。您用 `g++ -O2 -pthread -S ineffective.cpp -o -` 找到 `compute`，会看到本机 GCC 把 3000 次循环化成了 `imulq $4498500, %rax, %rax`。固定下来的只是乘数，结果仍然取决于参数。咱们不能把注释里估的 10 微秒当成每轮固定实测值。

## -O0 也一样

咱们只把整轮持锁版改用 `-O0` 编译，跑了约 4.99 秒。跟 `-O2` 的首遍比，多了约 3%。这个对照里没有原子版的未优化数据，咱们能确认的是关了优化以后，等待仍然发生在持锁的那段时间里。

## 原来的写法什么时候还能用

要是函数只往共享的 `map` 里插几条记录，插完就返回了，咱们让锁保护整个函数体也很自然。可要是还得等 IO 或者调用别人的回调，您就得看看它跟共享状态有什么关系。能独立做完的事，咱们可以放到锁外。需要一起完成的检查和更新，咱们还得放在同一个临界区里。

## 参考

- [std::mutex](https://en.cppreference.com/w/cpp/thread/mutex) 说明了独占访问的条件。咱们这里的四个线程争用同一个互斥量。
- [lock_guard 的构造和析构](https://eel.is/c++draft/thread.lock.guard) 可以用来核对咱们在哪儿拿锁、在哪儿解锁。

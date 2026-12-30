---
title: "到处用 shared_ptr，可没人真的共享所有权:按值传参的引用计数"
description: "听说 shared_ptr 自动释放内存，于是每个对象都用它管。可大多数对象只有一个主人。按值传 shared_ptr 每次调用都要加一次引用计数再减一次。libstdc++ 的加减带 __libc_single_threaded 分支，单线程走普通 mov 慢约 3 倍，多线程走 lock xadd，同一份按值传参比单线程慢约 46 倍，对引用是 310 倍。引用传递两档都是零。只有一个主人的对象用 unique_ptr 或者直接存值，真要共享才用 shared_ptr，传参用 const shared_ptr&。"
chapter: 16
order: 13
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 智能指针
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "少了一对中括号:unique_ptr<T> 管住了 new T[n]"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 到处用 shared_ptr，可没人真的共享所有权:按值传参的引用计数

这一篇是 Ineffective C++ 的第十三案，也是咱们“所有权与内存”组的第一篇。写过 `std::shared_ptr` 的您可能也这样：听说它把内存的释放都包了，new 出来的东西就全交给它管。

## 一段看起来很合理的 shared_ptr

咱们要看的代码不长，写它的人要一个节点，就顺手用 `std::make_shared` 管了起来，传给函数的时候也按值传，这么写看着挺自然的。源文件咱们从 `#include` 那行开始贴，顶上的 10 行注释头连同一个空行就省了。

```cpp
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

struct Node {
    std::string name = "node";
};

int depth_by_value(std::shared_ptr<Node> n) {          // 按值:复制引用计数
    return static_cast<int>(n->name.size());
}

int depth_by_ref(const std::shared_ptr<Node>& n) {     // 引用:零复制
    return static_cast<int>(n->name.size());
}

int main() {
    auto node = std::make_shared<Node>();
    constexpr int N = 10000000;

    auto t0 = std::chrono::steady_clock::now();
    int s = 0;
    for (int i = 0; i < N; ++i) s += depth_by_value(node);
    auto t1 = std::chrono::steady_clock::now();
    auto by_value = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    t0 = std::chrono::steady_clock::now();
    s = 0;
    for (int i = 0; i < N; ++i) s += depth_by_ref(node);
    t1 = std::chrono::steady_clock::now();
    auto by_ref = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    std::printf("N=%d\n", N);
    std::printf("by value: %lld us (s=%d)\n", static_cast<long long>(by_value), s);
    std::printf("by ref:   %lld us (s=%d)\n", static_cast<long long>(by_ref), s);
    std::printf("use_count after: %ld\n", node.use_count());
    return 0;
}
```

配套的代码放在 `code/volumn_codes/ineffective-cpp/13-shared-ptr-everywhere/` 目录里，咱们拿 g++ -O2 跑了三遍，按值传的三遍分别是 6265、6165、6510 微秒，引用传的三遍分别是 2166、2021、2078 微秒，按值传就比引用传慢了约 3 倍。程序末尾打出来的 `use_count` 始终是 1，函数里头它的起落，咱们留到`引用计数加在哪，锁在哪` 那部分再核对。

## 引用计数加在哪，锁在哪

咱们翻的是 g++ 16.2.1 在 -O2 下生成的汇编，按值循环所在的 main 里能数出 2 条 `lock xaddl`，它们干的活就是引用计数的一加一减。引用循环可是一条 `lock xaddl` 都没有的，g++ 把读取 size 的动作提到了循环外头，循环体里就剩了 `leal/subl/jne` 这么几条指令，这几条就是普通的整数运算和跳转，咱们在里头找不到一条 lock。咱们又拿 objdump -d 看了编出来的那个目标文件，数出来的 `lock xaddl` 一共就 4 条，main 里占了 2 条，一条落在了 `_M_release` 里，最后一条落在了 `_M_release_last_use_cold` 里，`_M_release` 就是 shared_ptr 析构时减引用计数的内部函数，`_M_release_last_use_cold` 是它处理最后一个引用时的慢路径。

汇编之外还有一层要紧的细节，libstdc++ 在引用计数每次加一和减一的地方，都插了一个 `__libc_single_threaded` 的运行时判断。按值循环的汇编里 `lock xaddl` 确实在场，加法安排在 `.L58` 的分支里，减法安排在 `.L69` 的分支里。您可别看汇编里有这几条就以为它们真跑了，单线程程序跑起来的时候，走的其实是普通 `mov`/`lea` 的内存加减。所以单线程下量出来的 3 倍差距，来自循环里多出来的读改写和分支判断，还有躲不开的释放检查，原子指令倒是一点都没参与。

咱们又把 use_count 打印了出来做核对，按值传参的时候，函数里头的 use_count 是 2，它是调用者手里的 1 加上参数副本的 1，等函数返回了又落回 1。引用传参就省心多了，函数里头的 use_count 从头到尾都是 1。clang++ 那边的数字更有意思，-O2 下按值三遍量出来的数是 44315/43690/44117 微秒，差不多有 g++ 的 7 倍，引用传参可三遍量出来的都是 0 微秒，咱们翻了 clang 的汇编，引用循环被折叠成了一次 `imull $10000000`，`imull` 干的就是乘法的活，一次乘法就把 1000 万次循环算完了，循环没了。

## 多线程下才是原子的代价

单线程的 3 倍已经够扎眼了，不过咱们想看看多线程会不会更狠，就又写了个多线程的变体，放在了 /tmp 下，而没有进配套目录。做法也挺直白的，咱们开了 4 个线程，各自把同一个 `shared_ptr` 按值传了 100 万次，对照组就换成了引用传，机器的 `nproc` 报 20，核够咱们用的，编译的时候带上 `-pthread` 就能跑。结果也量出来了，按值花了 116547 微秒，引用那边就只有 375 微秒了。您把两组总时间摊到每一次的传递上，多线程下按值传参每次摊到的是 29.1 纳秒，引用那边摊到的是 0.094 纳秒，按值对引用是 310 倍的差距。拿多线程的按值跟单线程的按值比，单线程按值 6265 微秒跑了 1000 万次，您把它摊到每一次上就是 0.63 纳秒，同一份代码就从 0.63 纳秒涨到了 29.1 纳秒，慢了 46 倍。多线程变体的代码就这几行，里头的 `sink_value` 和 `sink_ref` 就是前面的 `depth_by_value` 和 `depth_by_ref`，变体里改了名：

```cpp
constexpr int T = 4;
constexpr long long N = 1000000;
std::vector<long long> results(T, 0);
auto t0 = std::chrono::steady_clock::now();
{
    std::vector<std::thread> ts;
    for (int i = 0; i < T; ++i)
        ts.emplace_back([&, i] {
            long long acc = 0;                             // 每线程独立 acc，不共写
            for (long long k = 0; k < N; ++k) acc += sink_value(node);
            results[i] = acc;
        });
    for (auto& t : ts) t.join();
}
auto t1 = std::chrono::steady_clock::now();
auto by_value = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
// 引用那段结构一样，把 sink_value 换成 sink_ref
```

原因得从引用计数的实现里找。进程一旦变成了多线程，`__libc_single_threaded` 这个标志就清零了，清零之后计数的加减走的就是汇编里那几条原子指令，`引用计数加在哪，锁在哪` 那部分对着汇编已经交代过了。控制块是 shared_ptr 背后存引用计数的那块内存，它只有一份了，缓存行咱们数来数去也就一个。缓存行是 CPU 一次从内存读 64 字节的单位。4 个线程想改的偏偏是同一个计数，就都得把缓存行抢到手了才写得进，所以每一次原子加都在争，开销的大头就在这儿。咱们回头再看单线程，那 3 倍怎么来的，`引用计数加在哪，锁在哪` 那部分已经算过了，多跑的只是指令，数据的路径没动。多线程的 46 倍，才是原子加和缓存行竞争的真实开销，您别拿单线程的数字来套它。

## 只有一个主人，就别用 shared_ptr

绝大多数对象只有一个主人的时候，咱们就照着这个思路把配套目录里的 fixed.cpp 改了出来，改完的代码就剩这些：

```cpp
// 不参与所有权:传引用
int depth_by_ref(const Node& n) {
    return static_cast<int>(n.name.size());
}

int main() {
    auto node = std::make_unique<Node>();               // 唯一所有权
    constexpr int N = 10000000;
    // ... 循环 N 次调 depth_by_ref(*node)
}
```

咱们跑了三遍，耗时分别落在了 2025 微秒、2089 微秒、2159 微秒，和引用传 `shared_ptr` 的那一版处在同一个档位，编译的时候也是零警告。

改完之后您要是问为什么这样改，判断就落在对象的真实归属上，您照着挑就行：

- 只有一个主人的对象，咱们就用 `unique_ptr`，或者干脆就存值，让类型自己就把独占这件事说清楚了。
- 共享所有权真有需要的时候，咱们才用上 `shared_ptr`。传参要走 `const shared_ptr&`，您可别按值复制。
- 函数只是临时用一下对象、并不参与所有权的场合，咱们就传引用或者裸指针，别把管理类的类型写进参数里。

## 原来的写法什么时候还能用

咱们碰到对象真有多个主人的场合，按值传 `shared_ptr` 就是对的。比如缓存和调用方都各持了一份，函数里多出来的副本会把 `use_count` 抬到 2，也就多出了一份所有权。异步任务里的对象也类似，它还要接着用的话，生命周期就得靠函数里的副本来延长，这时候按值传参也是对的。不过咱们要分清场合，只读的函数并不改也不存这个对象，那就没必要再按值传了，走引用就够了。

## 参考

- [cppreference 的 shared_ptr](https://en.cppreference.com/w/cpp/memory/shared_ptr)，它写了不同对象在什么条件下可以不加同步地并发调用，也写了计数加减的实现建议，咱们查 `shared_ptr` 的并发细节时翻的就是它。
- [cppreference 的 unique_ptr](https://en.cppreference.com/w/cpp/memory/unique_ptr)，它说明了这个类型只能移动、不能复制，咱们要把它挪给别人的时候就得用 `std::move`。
- [Herb Sutter 的 GotW #91 Smart Pointer Parameters](https://herbsutter.com/2013/06/05/gotw-91-solution-smart-pointer-parameters/)，它讲了智能指针当参数怎么传，咱们改参数就是照着它的建议来的。

---
title: "一个没人管的线程，把整个进程带走了:std::thread 忘了 join"
description: "std::thread 对象离开作用域的时候如果仍然 joinable，析构函数调用 std::terminate()，Linux 下退出码 134，遗言 terminate called without an active exception。GDB 堆栈从 std_thread.h 第 184 行的析构函数指回作用域结尾。显式 join、显式 detach、默认构造的空线程都是退出码 0，detach 之后线程还在后台跑，进程一退出它就被带走。ASAN 不管这一段，g++ 与 clang++ 的常规警告都不报。标准明文规定析构函数这么做，它不是未定义行为。治本换 std::jthread，或者把 join 和 detach 写明白。"
chapter: 15
order: 14
difficulty: intermediate
platform: host
reading_time_minutes: 10
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
  - RAII守卫
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "循环还没走完，脚下的数组换了地方:范围 for 里 push_back"
  - "悬垂指针:释放之后,指针还活着"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一个没人管的线程，把整个进程带走了:std::thread 忘了 join

这一案写过 `std::thread` 的您可能中过:线程对象建好之后，等到作用域结束的时候，`join` 和 `detach` 您一个都没写。您手边有 g++ 或者 clang++，再带上 GDB 就能看到遗言是从哪一行喊出来的。读完这篇您就能认出这句遗言，说得出它的本质和前面几案有什么不同，也知道 C++20 以后该怎么少写一个 `join`。

## 把它造出来

咱们造一个线程，交给它一小会儿的活，然后在它还没干完的时候，就让 `std::thread` 对象离开了作用域。配套代码放在了 `code/volumn_codes/crash-lab/14-thread-forgot-join/`，下面贴的是 `crash.cpp` 里 `run_forgot` 这个函数的里层作用域，`worker` 的定义和几处 `printf` 咱们省略了:

```cpp
{
    std::thread t(worker, "forgot");  // 构造之后 joinable() 为 true
    std::printf("t.joinable() = %s, leaving scope without join or detach...\n",
                t.joinable() ? "true" : "false");
    // 【崩溃点】t 离开作用域，析构函数看到自己仍然 joinable，调用 std::terminate()
}
```

```text
creating a std::thread
t.joinable() = true, leaving scope without join or detach...
terminate called without an active exception
```

拿到的退出码是 134，按 Linux 的约定折算回来是 128 加上 6 号信号 SIGABRT，咱们连跑了八次，八次的最后一行都是同一句遗言，也就是进程被终止前打在屏幕上的最后那一句。这句 `terminate called without an active exception` 您可以拆成两半读:`terminate` 说明有人调用了 `std::terminate`，`without an active exception` 说明调用它的时候并没有异常正在传播。后面讲线程函数抛异常的那一案，遗言的后半句会换成 `after throwing an instance of`，两句话摆在一起就成了对照的一对。

## 遗言是析构函数喊出来的

咱们让 GDB 不设断点直接跑一遍，崩了以后堆栈是这样的。咱们截去了 libc 里 `raise` 和一个没名字的系统帧、libstdc++ 里两个没名字的系统帧，源文件的路径缩成了 `.../14-thread-forgot-join/`，`main` 的参数缩成了 `(...)`:

```text
Thread 1 "crash" received signal SIGABRT, Aborted.
#2  0x00007ffff7825685 in abort () from /usr/lib/libc.so.6
#5  0x00007ffff7c9a5ed in std::terminate() () from /usr/lib/libstdc++.so.6
#6  0x0000555555556883 in std::__terminate () at /usr/include/c++/16/x86_64-pc-linux-gnu/bits/c++config.h:358
#7  std::thread::~thread (this=0x7fffffffd5c0) at /usr/include/c++/16/bits/std_thread.h:184
#8  0x000055555555636e in run_forgot () at .../14-thread-forgot-join/crash.cpp:29
#9  0x00005555555566ef in main (...) at .../14-thread-forgot-join/crash.cpp:73
```

咱们从下往上读。29 行是 `run_forgot` 里那个作用域的右花括号，`t` 就是在这里析构的。`std::thread::~thread` 在 `std_thread.h` 的 184 行调了 `std::__terminate`，后者在 `c++config.h` 的 358 行调了 `std::terminate`，再往下就是 glibc 的 abort 了。这一回堆栈是老实的，错的是哪一行、崩的又是哪一行，中间隔着的五帧全在 libc 和 libstdc++ 里，一帧都不在咱们自己的代码里。崩溃的那一刻 `info threads` 里列着两个线程，主线程停在了 abort 里，另一个就是那个还没跑完的 worker。

## 标准规定析构函数这么做

咱们前面看过的案子里，从堆缓冲区溢出一直到范围 for 里的 `push_back`，死因都是挂在未定义行为名下的，这一案是不一样的。标准在 `[thread.thread.destr]` 里写的是:析构的时候如果 `joinable()` 为 true 就调用 `terminate`，不然的话什么也不做。所以您看到的 abort 是标准规定的动作，任何符合标准的实现都得在这一刻终止进程。同一处还附了一条注，说的是析构函数里悄悄 detach 或者悄悄 join，带来的正确性或者性能问题要等到抛异常的时候才暴露，所以难查，注里给的避法是保证析构函数执行的时候线程已经不再 joinable。至于咱们选 join 还是选 detach，注是没有替您选的，这个选择还是留在写代码的人手里。

## 三个邻居，三种结局

同一个程序咱们换三种写法，结局就分开了。`join` 模式在作用域结束之前就把 worker 等完了，`joinable()` 跟着变成了 false，析构函数也就什么也不做了。`detach` 模式把线程放了出去，`t` 也就不再代表它了，析构函数同样是什么都不做的。`empty` 模式里 `std::thread` 是默认构造的，它是一个从头到尾都没有关联过线程的对象:

```text
=== ./crash join ===
creating a std::thread
  worker join finished
joined thread destroyed without a word

=== ./crash detach ===
creating a std::thread
detached, t.joinable() = false
detached thread object destroyed without a word

=== ./crash empty ===
creating an empty std::thread
t.joinable() = false, leaving scope...
empty thread destroyed without a word
```

三种的退出码都是 0，连跑的八次都是这样。您再细看 `detach` 那一组，`join` 那一组里有的 `worker join finished` 那一行，在 `detach` 这一组里是没有出现的，线程的名字换成了 detach，它的 `worker detach finished` 本该打出来的。被放出去的线程还在后台睡觉，`main` 紧接着就返回了，而进程一退出，它连告别的机会都没有。这是 `detach` 的真实代价:对象这一头是干净了，线程那一头从此就没人等了。如果那个线程还会去碰 `main` 里的局部对象，事情就回到了[悬垂指针那一案](../a-memory-safety/02-use-after-free.md)的路子上，线程的生命周期在[卷五讲线程生命周期与 RAII 的那一篇](../../vol5-concurrency/chapter01-start-concurrency/05-thread-lifetime-and-raii.md)有专门的讲法，这里咱们就不展开了。

| 模式 | 作用域结束时的 `joinable()` | 退出码 | 线程的结局 |
|---|---|---|---|
| `forgot` | true | 134 | 进程被 abort，线程一起没了 |
| `join` | false，等它跑完了 | 0 | 正常结束 |
| `detach` | false，放手了 | 0 | 进程退出时被带走，没来得及打印 |
| `empty` | false，从来没有线程 | 0 | 没有线程 |

## ASAN 和编译器都不管这一段

咱们开 ASAN 跑 `forgot`，它是一种编译进程序里的内存错误检查器，拿到的还是同一句遗言、同一个退出码，它管的内存错误在这一案里压根不存在。咱们把 `crash.cpp` 交给 g++ 和 clang++，`-Wall -Wextra` 都是开着的，两家给的都是零条警告。clang-tidy 是 LLVM 项目里基于编译器前端做静态检查的工具，它的 `bugprone` 和 `concurrency` 两组也都是零条，它的 `cert` 组倒是报了一条 `cert-err33-c`，说的是 `main` 里 `setvbuf` 的返回值没有接，和本案的病灶无关。一个线程对象离开作用域的时候是否还 joinable，那得等程序跑起来了才知道，编译器的静态警告帮不上忙，能靠的只有代码审查和自己写的检查。

## Windows 那一半还没有记录

这一案的 Windows 结局还没有实测记录。MSVC 的线程对象析构时做的检查是同一条标准规定的，遗言文字和退出码会是另一套的，笔者没在 MSVC 上跑过，这里也就不贴输出了。

## 治本:别让析构函数面对一个没人管的线程

C++20 送来的是一个省心的类型 `std::jthread`，标准在 `[thread.jthread.cons]` 里写的是:析构的时候如果 `joinable()` 为 true，它的动作是调用 `request_stop()`，然后跟着的是 `join()`。配套的 `fixed.cpp` 的头一种写法用的就是它，作用域结束的时候咱们什么都没写，线程也安安稳稳地跑完了才走:

```cpp
{
    std::jthread t(task, 1);  // 作用域结束时自动 join
    std::printf("  leaving scope without join...\n");
}
```

咱们看另外的两种写法，第二种写法做的是把一批线程逐个 `join` 掉，第三种针对的是确实要放手的场合，写法是把 `detach` 明明白白地写出来，并且保证那个线程不再碰任何会提早离开的东西。三种都跑了下来，没有任何一个线程对象是在 joinable 的状态下被销毁的。

```text
fix 1: std::jthread
  leaving scope without join...
  task 1 finished
  jthread destroyed after its worker finished
fix 2: join every thread in a batch
  task 11 finished
  task 12 finished
  task 10 finished
  all 3 threads joined
fix 3: detach written out loud
  detached, t.joinable() = false
  detached worker finished before main returned
no thread object died while joinable
```

原来那样的写法什么时候还值得保留? `std::thread` 在 C++20 之前的工程里是唯一的选择，那就只能把 `join` 或者 `detach` 写在构造之后的头一件事上，或者用 RAII 的思路给它包一层，让析构函数替咱们做选择。RAII 指的是把资源的管理写进对象的构造和析构函数里，对象活着的时候资源就跟着在，对象销毁的时候资源也就跟着释放了。哪一种都比忘了强，因为忘了的代价是整个进程。

配套代码放在了 `code/volumn_codes/crash-lab/14-thread-forgot-join/`，`crash` 带的那个参数选的是 `forgot`、`join`、`detach` 或者 `empty`，您构建好以后四种都跑一遍。[下一案](15-sort-comparator-lte.md)还在标准库这一类，`sort` 的比较器写成了 `<=`，排完序首元素变成了 0。

## 参考

- [C++ 标准草案的 `[thread.thread.destr]`](https://eel.is/c++draft/thread.thread.destr)
- [C++ 标准草案的 `[thread.jthread.cons]`](https://eel.is/c++draft/thread.jthread.cons)
- [卷五: 线程生命周期与 RAII](../../vol5-concurrency/chapter01-start-concurrency/05-thread-lifetime-and-raii.md)

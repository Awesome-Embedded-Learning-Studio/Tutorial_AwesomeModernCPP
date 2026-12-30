---
title: "try 包着 join，异常还是把进程带走了：线程函数里抛了异常"
description: "主线程用 try/catch 包着 thread 的构造和 join，以为能接住 worker 线程里抛的异常。接不住，异常在另一个线程的栈上抛，主线程的 catch 在自己的栈上，异常从线程入口包装层冒出来没人接，std::terminate 被调，退出码 134。GDB 看到 throw 和 terminate 都在 worker 线程，主线程卡在 join 里，catch 在 main 的栈上但没机会执行。"
chapter: 15
order: 16
difficulty: intermediate
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - intermediate
  - 并发
  - 调试
  - 内存安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一个没人管的线程，把整个进程带走了:std::thread 忘了 join"
  - "引用计数是原子的，可它护不住两个指针:shared_ptr 的数据竞争"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# try 包着 join，异常还是把进程带走了：线程函数里抛了异常

## 写给谁看的

您写过 std::thread，多半也把它的构造和 join 包在 try/catch 里，心里想着外面的这层 catch 什么都能接住。可这篇文章里的程序就是这么写的，worker 线程里抛了个 std::runtime_error，进程却直接被 std::terminate 带走了。这一案讲的就是这个异常，它怎么把进程带走了，咱们又怎么把它带了回来。咱们把全篇读完，您就能说出为什么接不住，能说出异常落在哪个线程的栈上，还能说出最后是怎么把它带回来的。

跟着咱们看不需要什么稀罕工具，手边有 g++ 加 GDB 就够了，跑出来的每一步咱们都能对上号。

## 怎么走到这一步

这个场景咱们一眼就能看明白，main 里起了一个 worker 线程，worker 里抛了一个异常，main 又用 try/catch 把 std::thread 的构造，连同 join 一起包了起来。您多半觉得异常会被外面的 catch 接住，不过实际跑起来，进程连招呼都不打就没了。

```cpp
#include <cstdio>
#include <stdexcept>
#include <thread>

void worker() {
    throw std::runtime_error("from worker");
}

int main() {
    try {
        std::thread t(worker);
        t.join();
    } catch (const std::exception& e) {
        std::printf("caught: %s\n", e.what());
    }
    std::printf("after\n");
    return 0;
}
```

上面贴的是 main 和 worker 的要紧部分，源文件开头的 8 行头注释咱们没贴进来，后面正文引用的行号都是源文件 crash.cpp 的，您找行号的时候就照源文件数。

咱们把配套代码放在了 code/volumn_codes/crash-lab/16-exception-in-thread/ 里，crash.cpp 是闯祸的当事人，另有修好的 fixed.cpp，还有做三模式对照的 probe.cpp，下面的对照一节会用到 probe.cpp，讲修法的一节会用到 fixed.cpp。现在咱们只用其中的 crash.cpp，您把它编译一遍跑一遍就行。

```bash
g++ -std=c++17 -O0 -g -pthread crash.cpp -o crash
./crash
echo $?
```

`-pthread` 是链接线程库的选项，`-O0 -g` 是关掉优化、带上调试信息的组合，咱们等会儿拿 GDB 看栈上的帧，靠的就是 `-g` 带来的调试信息。

咱们敲完命令，您在终端上看到的是下面两行遗言，$? 给的退出码是 134。

```text
terminate called after throwing an instance of 'std::runtime_error'
  what():  from worker
```

您对着输出数一数咱们的预期，就知道差了多少。该接住异常的 caught: from worker 没打出来，负责收尾的 after 也没打出来，主线程里写的 catch 从头到尾一行都没执行。std::thread 把咱们的线程函数包了一层，咱们叫它入口包装层，异常在包装层冒出来的时候没人接，运行时就调了 std::terminate，进程跟着收到了 SIGABRT，134 对应的正是它。

## GDB：异常在哪个线程抛，terminate 在哪个线程调

您想看异常究竟是从哪个线程抛出来的，咱们可以让 GDB 执行 `catch throw`，它会让程序停在抛异常的那一刻，咱们再敲 `thread apply all bt`，两个线程的栈就都摆在眼前了。worker 线程(Thread 2)的栈是这样的：

```text
#0  0x00007ffff7cb5a9a in __cxa_throw () from /usr/lib/libstdc++.so.6
#1  0x000055555555526b in worker () at crash.cpp:15
#2  0x0000555555555a8b in std::__invoke_impl<void, void (*)()> (__f=@0x55555556b028: 0x555555555229 <worker()>) at /usr/include/c++/16/bits/invoke.h:63
#3  0x0000555555555a51 in std::__invoke<void (*)()> (__fn=@0x55555556b028: 0x555555555229 <worker()>) at /usr/include/c++/16/bits/invoke.h:98
#4  0x0000555555555a0c in std::thread::_Invoker<std::tuple<void (*)()> >::_M_invoke<0ul> (this=0x55555556b028) at /usr/include/c++/16/bits/std_thread.h:303
#5  0x00005555555559e0 in std::thread::_Invoker<std::tuple<void (*)()> >::operator() (this=0x55555556b028) at /usr/include/c++/16/bits/std_thread.h:310
#6  0x00005555555559c4 in std::thread::_State_impl<std::thread::_Invoker<std::tuple<void (*)()> > >::_M_run (this=0x55555556b020) at /usr/include/c++/16/bits/std_thread.h:255
```

`#0` 的 `__cxa_throw` 是 libstdc++ 里真正执行抛掷的运行时函数，编译器在每个 throw 的位置都生成了对它的调用，栈顶停在了它里面，就是 throw 刚发生的时候。`#1` 对着 crash.cpp:15 的 throw，它就是 `worker()` 函数本身的帧，所以异常就是在 worker 线程里抛出来的，源码里写的就是 `throw std::runtime_error("from worker")`。中间的 `#2` 到 `#5` 是标准库内部的转发帧（`std::__invoke_impl`、`std::__invoke` 这些名字），是它们把线程函数一层层调起来的。`#6` 的 `_State_impl::_M_run` 是 std::thread 给线程函数包的那一层，咱们写下的线程函数就跑在它里面，异常也就是从这一层一路冒出来的。`#6` 往下是 libstdc++ 和 libc 的帧，咱们截了。

主线程(Thread 1)的栈就短了，`#0` 到 `#2` 是 libc 里解不出名字的帧，按 glibc 的实现推断它们是 join 下面的等待，不过证据里咱们只看得到无名帧，`#3` 才是真正的 `std::thread::join()`，`#4` 就到了 `main()` 的 crash.cpp:21。主线程的 catch 在 main 的栈上，它只能接自己这个栈上展开的异常，worker 线程栈上的异常，主线程的 catch 就够不着了。

您还可以再补一个 `break std::terminate`，continue 之后它就又断下来了，terminate 也照样是在 worker 线程里调的。

## probe：直接调、放线程、detach 三种结局

terminate 既然是在 worker 线程里调的，那咱们把同样会抛 runtime_error 的线程函数挪个地方跑，结局就会跟着变了。前面提到的 probe.cpp 干的就是这件事，它备好了三种场合，负责切换场合的代码，咱们摘几行放在下面：

```cpp
if (std::strcmp(mode, "thread") == 0) {
    std::thread t(worker);
    t.join();
} else if (std::strcmp(mode, "detach") == 0) {
    std::thread t([] { std::this_thread::sleep_for(std::chrono::milliseconds(100)); throw std::runtime_error("late"); });
    t.detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return 0;
} else {
    worker();
}
```

三种场合跑下来的结局，咱们列成了下面的表：

| mode | 退出码 | 发生了什么 |
|------|--------|------------|
| direct | 0 | 主线程直接调了 `worker()`，catch 就接得住，打印了 `caught: from worker` 和 `after` |
| thread | 134 | worker 线程的栈里没人接，就触发了 terminate，把进程带走了 |
| detach | 0 | 进程在 worker 线程抛异常之前就退出了，throw 就没执行到 |

direct 的场合里，咱们在主线程中直接调用了 `worker()`，异常抛出的栈和 catch 等着的栈是同一个，所以主线程里的 catch 接得住它，程序打印了 `caught: from worker`，接着又打印了 `after`，退出码也就落在了 0。

thread 的场合可就不一样了，您把 `worker` 交给了 `std::thread`，worker 就在另一个新栈上跑了起来，可主线程的 catch 隔着一整条栈，够不到 worker 线程栈上的异常，所以运行时就调了 std::terminate，进程跟着就没了，退出码落在了 134。

detach 的场合要单独讲清楚，因为它偏偏是个时序窗口，安全的保证可谈不上。您看代码：worker 线程要睡满 100ms 才把异常抛出来，而主线程只睡了 50ms 就执行 `return 0`，整个进程跟着就退出了，worker 线程也一并没了，它的 `throw` 压根没执行到，所以屏幕上一个字都没留下。咱们连跑了 10 次，10 次就都停在了零输出上，拿到的退出码也全是 0，不过 10 次都没踩进窗口里，而这就证明不了 detach 安全。延时的数字一改，时序就可能反过来了，worker 线程的 `throw` 就有机会跑到进程退出的前面，运行时就又会调 terminate 了，所以您千万别拿它当安全的证据来用。

## 编译器为什么没拦，标准怎么说的

咱们拿 `-Wall -Wextra` 把 crash.cpp 编了一遍，g++ 16.2.1 编出来的是零警告，clang++ 23.1.7 编出来的也是零警告。

其实这不怪编译器，您看它检查的只是类型和语法，而异常会从哪个线程里冒出来，得等程序真的跑起来了才定得下来，编译期是看不出来的，所以它也就拦不了。

标准倒是一早把后果写明白了，它在讲 thread 构造函数的一节（[thread.thread.constr]）里写了这么一句原文：`If the invocation of invoke terminates with an uncaught exception, terminate is invoked ([except.terminate])`。咱们把这话翻过来就是，线程函数里要是抛了异常而没人接住，让它一路冲出了线程函数，那就得调 terminate 了。

不过异常的展开是按线程各管各的，您看 worker 线程里抛出的异常就沿着 worker 线程自己的栈往上找接它的人，主线程的 catch 块守的是主线程自己的栈，它可够不着隔壁的线程。所以 worker 线程里的异常要是没人接，展开到了头也找不到能接它的人，那就只能按标准说的调 terminate 了，整个程序也就跟着结束了。

## 修法：把异常从另一个线程带回来

思路倒是不复杂，worker 线程里就把异常接住了，咱们不让它冲出线程函数，接住了就把它存起来，主线程那边再来拿就好了。C++ 标准库正好给咱们备好了 `std::promise` 配 `std::future` 这么一对工具，worker 线程就用 `set_exception` 把异常存了进去，主线程那边调 `get()` 的时候就能把它取出来。

fixed.cpp 的要紧部分就这么几行，咱们把它贴在下面：

```cpp
void worker(std::promise<void> p) {
    try {
        throw std::runtime_error("from worker");
        p.set_value();
    } catch (...) {
        p.set_exception(std::current_exception());
    }
}

int main() {
    std::promise<void> p;
    std::future<void> f = p.get_future();
    std::thread t(worker, std::move(p));
    try {
        f.get();
    } catch (const std::exception& e) {
        std::printf("caught: %s\n", e.what());
    }
    t.join();
    std::printf("after\n");
    return 0;
}
```

清单里咱们把源文件的两处行内注释省了，两处说的意思，正文上面都已经写了。

`set_exception` 存进去的是一个 `std::exception_ptr`，也就是指向异常对象的一个指针，异常对象本身还是留着的，销毁的事也没有发生。咱们在主线程调 `f.get()` 的时候，要是里面存的正好是个异常，它就在主线程这边把同一个异常重新抛了出来。异常就这么跨过了线程的边界，落回了主线程的栈上，主线程自己的 catch 自然也就接得住了。

咱们编译跑了一遍，输出就这么两行：

```text
caught: from worker
after
```

这一遍咱们跑完，退出码落在了 0 上，主线程稳稳地接住了。

## 这一案带走了什么

您照着这一案复现的时候，想要的事情很朴素，就是 worker 线程里冒出来的异常有人接住，您也不想看到进程跟着死掉。您手边趁手的工具是 try/catch，可它和您要的东西对不上，因为 catch 管的是栈，进程不在它管的范围里。异常在哪个线程里抛的，就在哪个线程的栈上展开，主线程的 catch 够不着 worker 线程的栈。std::thread 的入口包装层不接异常，它就一路冒出了线程的入口，运行时就调用了 std::terminate，整个进程也就结束了。

您容易犯的错，是把外面的 try/catch 当成一张全局的网，以为任何线程里抛出的异常它都能兜住。它是兜不住的，因为 catch 块写在 main 的帧里，只看得到自己所在的调用链，worker 线程里抛出的异常压根不经过它。detach 的时序窗口您也别当成安全，线程一旦 detach 了就没人能 join 它，它要是抛出未处理的异常，到时候出面的还是 std::terminate，而且您连等它跑完的机会都没有了。

## 参考

- [std::thread 的构造函数 - cppreference.com](https://en.cppreference.com/w/cpp/thread/thread/thread)，列出了线程入口函数抛出异常时的行为，也就是调用 std::terminate，还写明了参数怎么拷进新线程。
- [标准草案的 thread.thread.constr 一节](https://eel.is/c++draft/thread.thread.constr)，标准原文就在这一节，入口包装层不接异常的规定就是从这里来的。
- [std::promise::set_exception - cppreference.com](https://en.cppreference.com/w/cpp/thread/promise/set_exception)，讲了怎么把异常装进 promise，再让持有 future 的线程在 get() 的时候把它接住，这就是跨线程传异常的标准办法。

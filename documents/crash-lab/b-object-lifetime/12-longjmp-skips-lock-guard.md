---
title: "锁还在手里，人已经跳走了:longjmp 跳过了 lock_guard 的析构"
description: "risky() 拿了 lock_guard，守卫还活着时 longjmp 跳回 main。析构没跑，锁没放，另一个线程永远等不到，退出码 124 是 timeout 杀的。longjmp 跳过带非平凡析构的对象就是未定义行为，g++ 和 clang++ 对此都零警告。治本是不用 longjmp 跳过带非平凡析构的对象，用异常或返回值，析构正常跑。"
chapter: 15
order: 12
difficulty: intermediate
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 并发
  - 调试
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "析构函数里别碰别人：全局对象的析构顺序跟链接命令反着走"
  - "把对象归零，虚表指针也没了：memset 抹掉了头八个字节"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 锁还在手里，人已经跳走了:longjmp 跳过了 lock_guard 的析构

## 写给谁看的

您要是从 C 过来，手里一直带着 setjmp/longjmp 的老习惯，接下去的文章就是为您准备的。您写过 std::mutex，lock_guard 的写法也熟，多半默认了守卫只要还活着，析构就一定会跟着跑了，可 longjmp 偏偏能越过还没析构的守卫，直接就跳回 setjmp 那儿了。

您把全文读完，下面的问题就都能自己讲清楚了：worker 线程手里的锁为什么一直放不开，编译器看见了为什么也不拦，代码要怎么改才稳妥。跟着做的门槛也不高，您手边只要有 g++ 或者 clang++ 和一个 GDB，您就能把每一步亲眼看一遍。

## 卡死现场怎么复现

下面就是 crash.cpp 里要紧的部分，开头的 8 行注释和五个 include 省了，剩下的咱们照原样贴给您看。

```cpp
std::mutex m;
std::jmp_buf env;

void worker() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::printf("worker: try lock\n");
    m.lock();
    std::printf("worker: got lock\n");
    m.unlock();
}

void risky() {
    std::lock_guard<std::mutex> g(m);
    std::printf("risky: locked, jumping\n");
    std::longjmp(env, 1);
}

int main() {
    std::thread t(worker);
    if (setjmp(env) == 0) risky();
    std::printf("main: back from longjmp, waiting worker\n");
    t.join();
    std::printf("main: done\n");
    return 0;
}
```

配套的代码放在 `code/volumn_codes/crash-lab/12-longjmp-skips-lock-guard/` 目录里，crash.cpp 就是您刚才看到的源码，fixed.cpp 是修好的版本，probe.cpp 是做对照实验用的，咱们只用 crash.cpp 就够了，另外两个您想翻就可以自己翻。

咱们拿 `timeout 3 ./crash` 跑一遍，过了三秒，timeout 就把还卡着的进程杀掉。stdout 要是接进文件或者管道里就变成全缓冲了，程序被 timeout 杀了的话，缓冲就跟着丢了，所以直接跑是看不到下面三行的，咱们在命令前面加 `stdbuf -o0` 关掉缓冲再跑一遍，看到的就是下面三行，打完就卡住了：

```text
risky: locked, jumping
main: back from longjmp, waiting worker
worker: try lock
```

您对着上面三行找，就该发现 `worker: got lock` 和 `main: done` 都没打出来了，worker 线程就堵在了 `m.lock()` 上，而主线程堵在 `t.join()` 上，两边就这么互相等下去了。程序自己是不打算退的，退出码 124 是 timeout 杀进程留下的，咱们要看的现场就停在 `worker: try lock` 这里。

## GDB 看两个线程各卡在哪

程序卡死不退的时候，gdb 还能替咱们把现场看清楚。咱们把要跑的命令写进 cmds.gdb，gdb 用 batch 模式跑咱们写好的命令，自己当父进程把程序拉起来了，跑了两秒就从外面给 gdb 发一个 SIGINT（就是 Ctrl+C 的中断信号），让 crash 这个程序停了下来，脚本里的 `thread apply all bt` 接着就把两个线程的栈都摆了出来。直接从外面 attach 是行不通的，因为本机的 ptrace_scope（内核管谁能 attach 的开关）设的是 1，gdb 是挂不上去的，所以采证才绕了这么一步。

```text
$ cat cmds.gdb
set trace-commands on
set pagination off
set confirm off
run
thread apply all bt
detach
$ gdb -batch -x cmds.gdb --args ./crash（后台跑，2 秒后 kill -INT）
```

两个栈打出来是这样的，Thread 1 是主线程的栈，Thread 2 是 worker 线程的栈，您挨个看，咱们就能对上号：

```text
Thread 2 (Thread 0x7ffff77ff6c0 (LWP 292824) "crash"):
#0  0x00007ffff789507e in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff789bb64 in pthread_mutex_lock () from /usr/lib/libc.so.6
#2  0x0000555555555490 in std::mutex::lock() ()
#3  0x0000555555555284 in worker() ()
#4  0x0000555555556165 in void std::__invoke_impl<void, void (*)()>(std::__invoke_other, void (*&&)()) ()

Thread 1 (Thread 0x7ffff7f6f780 (LWP 292821) "crash"):
#0  0x00007ffff78a0ac2 in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff7894e59 in ?? () from /usr/lib/libc.so.6
#2  0x00007ffff789a06d in ?? () from /usr/lib/libc.so.6
#3  0x00007ffff7cea8e4 in std::thread::join() () from /usr/lib/libstdc++.so.6
#4  0x000055555555539e in main ()
```

您看最顶上的 #0，剩下的只有两个问号，它是 libc 里的 futex 等待（线程停在内核里等一件事发生的机制），本机的调试符号（把地址翻回函数名用的参照数据）没装，名字就解不出来了。往下就清楚了，#1 是 libc 里 `pthread_mutex_lock` 的帧，#2 是 `std::mutex::lock()` 自己的帧，#3 就是 `worker()` 的帧，也就是 `m.lock()` 在跑的地方。栈引到 #4 就停了，worker 线程 #4 往下是 std::thread 的包装层和 libc 的帧，咱们截了。您把上面几帧连起来看就明白了，worker 线程要的锁就是 `m`，它等的是一把永远放不掉的锁，所以就睡在内核里了。

主线程的栈您再看，就短多了，五个帧就看全了。顶上的 #0 同样是个解不出名字的 futex 等待，道理和 worker 那边是一样的，#1 和 #2 也都是 libc 里解不出名字的帧。#3 是 `std::thread::join()` 自己的帧，代码是 libstdc++ 里的，#4 就是 `main ()` 的帧，卡的位置就是 `t.join()` 的调用点。所以主线程等 worker 收工，worker 不结束的话，主线程的 `t.join()` 就一直不返回。

您把两边的处境拼到一起看，僵局就清楚了，worker 线程等一把永远放不掉的锁，主线程等一个永远收不了工的线程，两个各等各的，就都停在原地了。咱们光凭这个现场还断不出析构跑没跑，下一节就拿探针把它证明给您看，探针就是咱们写的 probe.cpp，下面咱们就叫它探针。

## probe:longjmp 跳过了析构，throw 没有

咱们在探针里把锁换成带打印的守卫对象，让它分别在 longjmp 和 throw 的路径里各走一遍。守卫对象出生的时候就打一行 ctor，走的时候打一行 dtor，少了它的 dtor，您就知道析构没跑了。

探针的代码不长，咱们把 probe.cpp 的要紧部分贴出来，开头那段注释和三个 include 省了，您对照后面的输出看就明白了。

```cpp
struct Guard {
    const char* name;
    explicit Guard(const char* n) : name(n) { std::printf("%s: ctor\n", name); }
    ~Guard() { std::printf("%s: dtor\n", name); }
};

std::jmp_buf env;

void via_longjmp() {
    Guard g("longjmp guard");
    std::longjmp(env, 1);
}

void via_throw() {
    Guard g("throw guard");
    throw std::runtime_error("x");
}

int main() {
    std::printf("--- longjmp ---\n");
    if (setjmp(env) == 0) via_longjmp();
    std::printf("back from longjmp\n");

    std::printf("--- throw ---\n");
    try { via_throw(); } catch (const std::runtime_error&) { std::printf("caught\n"); }
    return 0;
}
```

```text
--- longjmp ---
longjmp guard: ctor
back from longjmp
--- throw ---
throw guard: ctor
throw guard: dtor
caught
```

您看 longjmp 部分的输出，longjmp guard 的 ctor 打出来了，它后面的 dtor 却迟迟没出现，接着就直接是 back from longjmp 了。守卫的析构函数压根没跑，longjmp 一跳就把中间的清理全跳了过去，咱们想看的 dtor 始终没等来。

您再对照 throw 部分的输出，ctor 和 dtor 一前一后都打了，最后打出来的才是 caught。异常往外抛的时候，栈展开就开始了，也就是把沿途的局部对象挨个销毁了一遍，Guard 的析构就落在了这个过程里，咱们这才看到了 dtor。

探针把 longjmp 和 throw 的差别摆在眼前了，咱们回到 lock_guard 上，它的套路和您刚见过的 Guard 一模一样，都是 RAII 的典型用法，也就是资源跟着对象的生命周期走，构造的时候拿锁，析构的时候放锁。longjmp 直接把析构跳过去了，放锁的代码就永远轮不到执行，锁就这么一直没放，别的线程可就再也进不来了。

## 编译器为什么没拦，标准怎么说的

您把 `crash.cpp` 交给 g++ 16.2.1 和 clang 23.1.7 编译，两家的输出都干净得很，加了 `-Wall -Wextra` 以后警告数也还是零。咱们总指望编译器能把危险的写法拦下来，可 g++ 和 clang 偏偏都不诊断 `longjmp` 的这个问题，风险就一路留到了运行期。

标准的说法很直接，咱们把草案里的原话放在行内代码里：`A setjmp/longjmp call pair has undefined behavior if replacing the setjmp and longjmp by catch and throw would invoke any non-trivial destructors for any objects with automatic storage duration`。咱们把它翻成中文，就是说这对 `setjmp` 和 `longjmp` 的调用，要是替换成 `catch` 和 `throw` 的话会调到任何自动对象（自动对象就是咱们平时说的局部变量）的非平凡析构（非平凡说的是析构函数真要干活的），行为就是未定义的。`longjmp` 跳过带非平凡析构的守卫，落到的正是这个条款里。所以 g++ 生成的代码直接跳过去、不跑析构，其实并不算它错了，这就是未定义行为允许的许多种做法当中的一种，换成别的编译器，您可能看到的就是别的结果。

## 修法：用异常代替 longjmp

思路没什么难的，要提前退出的话，咱们就用异常把错误抛出去，栈展开自然会接手收尾的活儿，一件也不会漏的。`fixed.cpp` 就按咱们刚才说的思路改，`risky()` 里改成直接 `throw` 了，您在主线程这边就用 `try` 把异常接住。下面只贴了 `risky()` 和 `main`，开头的 4 行注释、五个 include、`std::mutex m` 的声明和整个 `worker()` 函数都省了，`throw` 行尾的小注释也没带：

```cpp
void risky() {
    std::lock_guard<std::mutex> g(m);
    std::printf("risky: locked, throwing\n");
    throw std::runtime_error("early exit");
}

int main() {
    std::thread t(worker);
    try {
        risky();
    } catch (const std::runtime_error&) {
        std::printf("main: caught, lock released by ~lock_guard\n");
    }
    t.join();
    std::printf("main: done\n");
    return 0;
}
```

`risky()` 里的 `throw` 一抛出来，栈展开就跟着开始了，展开路过 `risky()` 的时候会调 `lock_guard` 的析构，锁就放了，worker 线程随后也就拿到锁了。主线程这边您只要把异常接住就行，放锁的活儿归析构函数管，不用您自己动手。程序跑出来的输出是这样的，咱们看到的退出码是 0，worker 线程也确实拿到了锁：

```text
risky: locked, throwing
main: caught, lock released by ~lock_guard
worker: try lock
worker: got lock
main: done
```

## 这个案子带走了什么

咱们回头看 crash.cpp，它多半是从 C 里把 `longjmp` 的习惯带过来的，咱们在 C 里压根见不到析构函数，`longjmp` 跳回去的时候，栈就直接退了，也没有什么要收尾的。可到了 C++ 里就不一样了，咱们写的 RAII 对象全靠析构收尾，锁是靠析构放的，文件也是靠析构关的，跳过了析构就等于跳过了收尾，资源就这么漏掉了。

您容易犯的错是把 `lock_guard` 想得太可靠了，您要是以为锁拿在了手里就一定会放，那就把前提想漏了。`lock_guard` 只在析构跑的时候才放锁，绕开析构的路都会把放锁的时机给绕掉，`longjmp` 当然算一个，`detach` 这样的路数也算一个。咱们看代码的时候别光看锁拿没拿到，还得看看每一条退出路径上的析构跑不跑得起来。

## 参考

- [cppreference 的 setjmp](https://en.cppreference.com/w/cpp/utility/program/setjmp)
- [cppreference 的 longjmp](https://en.cppreference.com/w/cpp/utility/program/longjmp)
- [标准草案的 csetjmp.syn](https://eel.is/c++draft/csetjmp.syn)

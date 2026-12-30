---
title: "引用计数是原子的，可它护不住两个指针:shared_ptr 的数据竞争"
description: "两个线程同时访问同一个全局 std::shared_ptr，一个赋值一个拷贝。shared_ptr 里装着对象指针和控制块指针两个指针，两次 8 字节的访问不是整体，读线程可能抄到新对象指针配旧控制块的撕裂组合，引用计数记到了错误的控制块上，真实的控制块被提前销毁，后面再去碰它就是释放之后再用。本机连跑十次崩十次，GDB 抓到的一次退出码 139 崩在 _M_release 里，拿的是一个已经销毁的控制块。抓到的另一次退出码 134 遗言是 pure virtual method called，因为控制块被销毁过之后虚表指针已经换成了基类的。TSan 报 8 字节读对 8 字节写，位置是 16 字节的 gsp。加一把 mutex 或者换成 std::atomic<std::shared_ptr<T>> 各连跑六次都是 0。"
chapter: 15
order: 17
difficulty: advanced
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - advanced
  - 智能指针
  - shared_ptr
  - 引用计数
  - atomic
  - mutex
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一个没人管的线程，把整个进程带走了:std::thread 忘了 join"
  - "同一块内存，我释放了两次:double free"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 引用计数是原子的，可它护不住两个指针:shared_ptr 的数据竞争

这一案写过 `std::shared_ptr` 的您未必想过:计数用的是原子操作，可同一个 `shared_ptr` 对象被两个线程同时碰的时候，照样是要出事的。您手边有 g++ 或者 clang++，再带上 GDB 就能跟着看两种死法的堆栈。读完这篇您就能说清原子计数到底护住了什么、没护住什么，也知道同步该加在什么地方。

## 把它造出来

一个全局的 `shared_ptr<int>`，一个线程干的活是不停地往里面放新值，另一个线程干的活是不停地从它拷贝出副本。配套代码放在了 `code/volumn_codes/crash-lab/17-shared-ptr-data-race/`，`race` 模式演的就是这段，咱们下面贴的是节选，两个线程的 lambda 咱们展开写了，还给两边加上了写线程和读线程两个标签，循环体里读线程那行源码的注释咱们换成了自己的说法，写线程那行的注释咱们去掉了，`stop` 是一个控制线程收工的原子布尔量:

```cpp
std::shared_ptr<int> gsp = std::make_shared<int>(0);

// 写线程
for (long i = 1; !stop; ++i)
    gsp = std::make_shared<int>(static_cast<int>(i));

// 读线程
while (!stop) {
    std::shared_ptr<int> local = gsp;   // 从 gsp 拷贝一份
    (void)*local;
}
```

咱们让每次跑 300 毫秒，连跑了十次，十次都倒下了，死法分成了两种:

```text
run  1 exit=139
run  2 exit=139
run  3 exit=139
run  4 exit=139
run  5 exit=139
run  6 exit=139
run  7 exit=134
run  8 exit=134
run  9 exit=134
run 10 exit=134
```

其中的六次退出码是 139，对应的是段错误 SIGSEGV，另外四次退出码是 134 了，记录下来的遗言都是 `terminate called without an active exception`。咱们下面用 GDB 单独抓到的那一次，这句的前面还多了一行 `pure virtual method called`。后面那半句您在 [std::thread 忘了 join 那一案](../c-standard-library/14-thread-forgot-join.md)里见过，前面那半句是新的。咱们看 `shared_ptr` 里到底装了什么。

## 它里面装着两个指针

咱们打印过 `sizeof(std::shared_ptr<int>)`，它的大小是 16 个字节，里面装着的是两个指针:一个指向被管理的 `int`，另一个指向的是控制块，引用计数也就是记在控制块里的。咱们跟着读线程那一句拷贝走一遍，它做的头一步是把对象指针和控制块指针各抄一份过去，第二步才是给控制块里的计数加一，两步加起来才是咱们看到的那一句拷贝。写线程那一句赋值把两个指针换成新的，旧控制块里的计数也就跟着减一了。两个线程各自的每一步都没有问题，原子计数也确实是起了作用的，问题出在了步与步之间，另一个线程是随时都可能插进来的。

咱们把两个线程交错时能拼出来的搭配排一排:读线程可能抄到新的对象指针配旧的控制块指针，咱们也可能看到它反过来抄成新控制块配旧对象，至于下面抓到的两次各是哪一种，从堆栈上是分辨不出来的。咱们看到不管是哪一种搭配，后面的加一和减一都记到了错误的控制块上。于是某个真实的控制块也就被多减了一次，引用计数也就归了零，对象和控制块也就被提前销毁了，而另一个线程手里握着的指针还指着它们，所以它接下来再去碰这块内存，碰到的就是释放之后的东西了。

## 两种死法的堆栈

咱们让 GDB 反复跑 `race`，把两种结局的堆栈各抓了一份。下面贴的两个栈只截了两头:139 那个截去了栈底三个没名字的系统帧，134 那个截去了栈顶 `raise`、`abort` 和三个没名字的系统帧，还有栈底的两帧。中间的帧都是原样的，只把 `(__gnu_cxx::_Lock_policy)2` 这个模板参数缩成了 `2`，源文件的路径缩成了 `.../17-shared-ptr-data-race/`，标准库头文件的路径缩成了 `.../bits/`。139 的那一次，读线程正在析构它自己的 `local`:

```text
Thread 3 "crash" received signal SIGSEGV, Segmentation fault.
#0 0x000055555555835f in std::_Sp_counted_base<2>::_M_release (this=0x7ffff0000ba0) at .../bits/shared_ptr_base.h:423
#1 0x0000555555558841 in std::__shared_count<2>::~__shared_count (this=0x7ffff6ffdd08) at .../bits/shared_ptr_base.h:1137
#2 0x0000555555558580 in std::__shared_ptr<int, 2>::~__shared_ptr (this=0x7ffff6ffdd00) at .../bits/shared_ptr_base.h:1611
#3 0x000055555555859c in std::shared_ptr<int>::~shared_ptr (this=0x7ffff6ffdd00) at .../bits/shared_ptr.h:175
#4 0x0000555555556356 in operator() (__closure=0x5555555731a8) at .../17-shared-ptr-data-race/crash.cpp:36
#5 0x0000555555557f49 in std::__invoke_impl<void, run_race()::<lambda()> >(std::__invoke_other, struct {...} &&) (__f=...) at .../bits/invoke.h:63
#6 0x0000555555557dd3 in std::__invoke<run_race()::<lambda()> >(struct {...} &&) (__fn=...) at .../bits/invoke.h:98
#7 0x0000555555557c4e in std::thread::_Invoker<std::tuple<run_race()::<lambda()> > >::_M_invoke<0>(std::_Index_tuple<0>) (this=0x5555555731a8) at .../bits/std_thread.h:303
#8 0x0000555555557b56 in std::thread::_Invoker<std::tuple<run_race()::<lambda()> > >::operator()(void) (this=0x5555555731a8) at .../bits/std_thread.h:310
#9 0x0000555555557aaa in std::thread::_State_impl<std::thread::_Invoker<std::tuple<run_race()::<lambda()> > > >::_M_run(void) (this=0x5555555731a0) at .../bits/std_thread.h:255
```

咱们看，`_M_release` 是引用计数减一的地方，它的 `this` 是 `0x7ffff0000ba0`。这个地址以 `0x7ffff0…` 开头，和主线程 `[heap]` 的 `0x5555…` 不一样，它落在了 glibc 给工作线程另开的一段 malloc 堆区里，写线程 `make_shared` 出来的控制块本来就住在这段。所以咱们手里拿着的控制块地址是真实的、合法分配过的，出错的地方在于它已经被提前销毁了。拿它当控制块去解引用的时候，CPU 当场就拒绝了。134 的那一次，同一个位置换了一句遗言:

```text
pure virtual method called
terminate called without an active exception
#5 0x00007ffff7c9a5ed in std::terminate() () from /usr/lib/libstdc++.so.6
#6 0x00007ffff7cb6705 in __cxa_pure_virtual () from /usr/lib/libstdc++.so.6
#7 0x0000555555558db9 in std::_Sp_counted_base<2>::_M_release_last_use (this=0x7ffff0000ca0) at .../bits/shared_ptr_base.h:174
#8 0x0000555555558816 in std::_Sp_counted_base<2>::_M_release_last_use_cold (this=0x7ffff0000ca0) at .../bits/shared_ptr_base.h:198
#9 0x000055555555840d in std::_Sp_counted_base<2>::_M_release (this=0x7ffff0000ca0) at .../bits/shared_ptr_base.h:430
#10 0x0000555555558841 in std::__shared_count<2>::~__shared_count (this=0x7ffff6ffdd08) at .../bits/shared_ptr_base.h:1137
#11 0x0000555555558580 in std::__shared_ptr<int, 2>::~__shared_ptr (this=0x7ffff6ffdd00) at .../bits/shared_ptr_base.h:1611
#12 0x000055555555859c in std::shared_ptr<int>::~shared_ptr (this=0x7ffff6ffdd00) at .../bits/shared_ptr.h:175
#13 0x0000555555556356 in operator() (__closure=0x5555555731a8) at .../17-shared-ptr-data-race/crash.cpp:36
```

这回计数确实减到了零，`_M_release_last_use` 该去销毁对象了。咱们看它调的是什么，它调的是控制块上的虚函数 `_M_dispose`，可这个控制块是已经被销毁过一次的，存虚表指针的位置早就换成了基类的虚表，`_M_dispose` 在基类那边是纯虚的，于是 libstdc++ 报出了 `pure virtual method called`。

您可能要问，被管理的只是一个普普通通的 `int` 对象，遗言里怎么会出现 `pure virtual` 这样的字眼。咱们回到控制块上看，它自己就是一个带虚函数的对象，虚函数是给 `shared_ptr` 和 `make_shared` 这几种不同的创建方式共用一套引用计数接口用的，所以析构走的是虚表。读线程是在 36 行析构 `local` 的，写线程此时正忙着的是 `make_shared` 下一个，两边谁都没做错自己的事。

## TSan 把竞争指到了字节

咱们开 TSan 跑一遍，报告把两个线程各访问了几个字节、在哪个对象的哪一行说得一清二楚。下面贴的是节选，长路径缩成了 `.../bits/` 和 `.../17-shared-ptr-data-race/`，`(__gnu_cxx::_Lock_policy)2` 这个模板参数缩成了 `2`，地址和帧后面的偏移、构建标识也去掉了。两个栈的删法也不一样:读栈留了最上面的 `#0` 和落到 `crash.cpp` 的 `#2`，中间的 `#1` 和底下线程库的帧截去了。写栈留了 `#1`、`#3`、`#4` 三帧，最上面 `std::swap` 那一帧 `#0`、`__shared_ptr` 的 `operator=` 那一帧 `#2`，还有底下线程库的帧都截去了。帧号是原样的，所以跳着走:

```text
WARNING: ThreadSanitizer: data race (pid=411)
  Read of size 8 at 0x5555555621c0 by thread T2:
    #0 std::__shared_ptr<int, 2>::__shared_ptr(std::__shared_ptr<int, 2> const&) .../bits/shared_ptr_base.h:1609
    #2 operator() .../17-shared-ptr-data-race/crash.cpp:33

  Previous write of size 8 at 0x5555555621c0 by thread T1:
    #1 std::__shared_ptr<int, 2>::swap(std::__shared_ptr<int, 2>&) .../bits/shared_ptr_base.h:1773
    #3 std::shared_ptr<int>::operator=(std::shared_ptr<int>&&) .../bits/shared_ptr.h:439
    #4 operator() .../17-shared-ptr-data-race/crash.cpp:27

  Location is global 'gsp' of size 16 at 0x5555555621c0
```

读的那 8 个字节和写的那 8 个字节是同一个地址 `0x5555555621c0`，报告最后一句说这里是 16 个字节的全局变量 `gsp`。所以两边正抢着的是里面的同一个指针，另外那 8 个字节是不是也被换过了，报告是没有说的，读程序的咱们自己也就不知道了。TSan 版的程序咱们连跑了六次，五次的退出码是 134，剩下的那一次是 132，每次都在报出竞争之后自己停下了，不会给您看撕开之后的那一对死法。

## 标准怎么说

标准在 `[util.smartptr.shared.general]` 里写的是，为了判断数据竞争这件事，成员函数访问和修改的范围只有 `shared_ptr`、`weak_ptr` 对象本身，它们指向的对象是不碰的。这句话的言外之意是，两个不同的 `shared_ptr` 对象哪怕指向同一个 `int`，分别被两个线程碰是没有问题的。可咱们这一案里被碰的是同一个对象，这就落进数据竞争的定义里了。同一份标准的拷贝构造还有一条后置条件，`get()` 和 `use_count()` 都要等于被拷贝的那个对象，撕开之后的 `local` 恰好把 `get()` 和 `use_count()` 的值从两个不同的来源拼到了一起。

## 加一把锁，或者换一个原子的类型

咱们用 `locked` 模式把每一次读写都放进同一把 `std::mutex`，用 `atomic` 模式把全局变量换成了 `std::atomic<std::shared_ptr<int>>`，两种写法咱们各连跑了六次，六次的退出码都是 0:

```text
locked: 0 0 0 0 0 0     reader made 736209 copies, survived, final use_count = 1
atomic: 0 0 0 0 0 0     reader made 547897 copies, survived, final use_count = 2
```

C++20 给了一个特化 `std::atomic<std::shared_ptr<T>>`，咱们用它的话，`store` 和 `load` 是把两个指针当成一个整体来替换的，读线程要么拿到完整的旧值，要么拿到完整的新值，不会再拿到拼错的组合。锁的版本多了一道加锁解锁的开销，这一轮量到的拷贝次数两边是同一个量级，哪个更快要看您的场景，这一案只关心的是哪个不死。

## ASAN 和编译器

咱们开 ASAN 跑 `race`，它是 AddressSanitizer 的简称，专门查内存访问错误的一种消毒器。四次里两次报了 `heap-use-after-free`，一次报的是 `SEGV`，一次连 ASAN 都没来得及报就被 `pure virtual method called` 终止了。ASAN 查的是内存访问，数据竞争本身它是不报的。TSan 就不一样了，它的全名叫 ThreadSanitizer，专门检测多线程之间没有同步的读写，前面讲 TSan 把竞争指到字节的时候，咱们靠的就是它。咱们把 `crash.cpp` 交给 g++ 和 clang++，`-Wall -Wextra` 都是开着的，两家给的都是零条警告，clang-tidy 的 `concurrency` 一组也是零条，这一案里编译器是帮不上忙的。

## Windows 那一半还没有记录

这一案的 Windows 结局还没有实测记录。MSVC 的 `shared_ptr` 同样是两个指针，析构和赋值的实现在细节上不同，死法和遗言也就跟着变了，笔者没在 MSVC 上跑过，这里也就不贴输出了。

## 治本:同一个对象只让一个线程碰

配套的 `fixed.cpp` 演了三种做法。咱们看头一种做法，一把 `std::mutex` 把每一次读写都护住了，和上面 `locked` 模式做的是同一件事。第二种换成了 `std::atomic<std::shared_ptr<T>>`，省掉了手写的锁。第三种做法把可共享的状态从根上去掉了，生产者造好一批指针交了出去，之后谁都不再写它们了，消费者那边的活也只是逐个读那批指针，两边碰的都是只读的东西，所以咱们在这里看不到谁在改，竞争也就无从谈起了。三种跑下来的退出码都是 0。

```text
fix 1: reader made 489952 copies
fix 2: reader made 528571 copies
fix 3: consumer read 17372712 times
nothing torn, exit code will be 0
```

原来那样的写法什么时候还成立? 不同的 `shared_ptr` 对象被不同的线程碰，哪怕它们指向的是同一个对象，这是标准允许的，计数是有原子操作护着的。出事的只是同一个 `shared_ptr` 对象被多个线程读写，工程里常见的来路是一个全局的或者成员里的 `shared_ptr`，一个线程给它赋了值，另一个线程做的是从它拷贝。看到那样的结构的时候，您就到了该加锁或者换类型的地方。

配套代码放在了 `code/volumn_codes/crash-lab/17-shared-ptr-data-race/`，构建出来的 `crash` 接受一个命令行参数选模式，不带参数的时候跑的是 `race`，您构建好以后把 `./crash race`、`./crash locked`、`./crash atomic` 三种各跑上几遍，`race` 每次给的死法不一定相同。[下一案](18-condvar-lost-wakeup.md)还在并发与等待的门类，这回进程不崩，只是永远等下去:`notify` 来早了，`wait` 没听见。

## 参考

- [C++ 标准草案的 `[util.smartptr.shared.general]`](https://eel.is/c++draft/util.smartptr.shared.general)
- [C++ 标准草案的 `[util.smartptr.shared.const]`](https://eel.is/c++draft/util.smartptr.shared.const)
- [ThreadSanitizer C++ Manual](https://github.com/google/sanitizers/wiki/ThreadSanitizerCppManual)

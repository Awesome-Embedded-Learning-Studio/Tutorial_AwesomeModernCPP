---
title: "崩溃实验室:错误在这里,崩在那里"
description: "C++ 崩溃案件库——每个案子都有故意崩给您看的代码、修好的版本,和把凶手逼出来的调试实录"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# 崩溃实验室:错误在这里,崩在那里

嘿！欢迎来到笔者的小巧思环节。我说我在查一个软件的子模块的崩溃问题而差点崩溃的时候，突然有一个点子。我说这个世界上，好像还真没有专门，专门讲解崩溃排查的cases。尽管我们总是说——嘿朋友，您应该挂上您那该死的GDB调试器，跟我一起看那没头没尾的不知道崩到什么B地方的堆栈上去。这就是排查崩溃。

他们的原因，负责的说，可以从单纯的简单，也就是纯自己脑抽了访问了释放对象，到回调访问失效对象，时序间隔访问空指针，在神秘时刻突然访问了释放的对象而其他引用没有置空。。。随便的说都是C++中常见导致崩溃的原因，我都见过。

我希望这一系列的内容，可以分享一下我作为一个一般路过的C++开发者在自己实际开发中遇到的一些崩溃类型，方便各位之后在实际的，其实不管是C，还是C++，都能写出来崩溃少一些的代码。

PS：写自这几天加班到半夜处理狗屎崩溃的 CharlieChen114514

## 按门类找案子

咱们把 22 案分在六个门类里，编号按门类的先后接着往下排，跟配套代码目录一致，您顺着 01 读到 22 就是推荐的顺序。第 01–03 案已发布，您可以对照 Linux 和 Windows 两边的记录看。第 04–22 案已通过内审，等作者验声，Windows 侧的实测还没补齐。

### [内存安全](a-memory-safety/index.md)

- [01 · 空指针解引用](a-memory-safety/01-null-deref.md)
- [02 · 释放之后，指针还活着](a-memory-safety/02-use-after-free.md)
- [03 · 写出了堆缓冲区的边界](a-memory-safety/03-heap-buffer-overflow.md)
- [04 · 同一块内存释放了两次](a-memory-safety/04-double-free.md)
- [05 · 用 `unique_ptr<T>` 管 `new T[n]`](a-memory-safety/05-unique-ptr-owns-array.md)
- [06 · `main` 里开了个 40 MB 的局部数组](a-memory-safety/06-huge-stack-array.md)
- [07 · 程序正常退出，100 个对象没人释放](a-memory-safety/07-memory-leak.md)

### [对象生存期](b-object-lifetime/index.md)

- [08 · `string_view` 接了临时 `string`](b-object-lifetime/08-string-view-dangling.md)
- [09 · `memset` 把虚表指针抹成了 0](b-object-lifetime/09-memset-wipes-vptr.md)
- [10 · 全局对象的初始化顺序](b-object-lifetime/10-static-init-order.md)
- [11 · 全局对象的析构顺序](b-object-lifetime/11-static-destroy-order.md)
- [12 · `longjmp` 跳过了 `lock_guard` 的析构](b-object-lifetime/12-longjmp-skips-lock-guard.md)

### [标准库](c-standard-library/index.md)

- [13 · 范围 `for` 循环里调用 `push_back`](c-standard-library/13-push-back-in-range-for.md)
- [14 · `std::thread` 忘了 `join`](c-standard-library/14-thread-forgot-join.md)
- [15 · `sort` 的比较器写成了 `<=`](c-standard-library/15-sort-comparator-lte.md)
- [16 · 线程函数里抛了异常](c-standard-library/16-exception-in-thread.md)

### [并发与等待](d-concurrency-and-waiting/index.md)

- [17 · `shared_ptr` 一边赋值一边拷贝](d-concurrency-and-waiting/17-shared-ptr-data-race.md)
- [18 · 条件变量丢了唤醒](d-concurrency-and-waiting/18-condvar-lost-wakeup.md)

### [算术](e-arithmetic/index.md)

- [19 · 整数除法的几种结局](e-arithmetic/19-integer-division.md)
- [20 · 移位数写成了类型宽度](e-arithmetic/20-shift-overflow.md)
- [21 · 有符号整数溢出](e-arithmetic/21-signed-overflow.md)

### [优化之后](f-after-optimization/index.md)

- [22 · 换了优化等级，结果就变了：严格别名](f-after-optimization/22-strict-aliasing.md)

## 怎么跑配套代码

您在仓库的 `code/volumn_codes/crash-lab/` 下找到同编号的目录，进入目录后执行 `cmake -B build && cmake --build build`，再按正文里的命令运行。除了出错的版本和修好的版本，有些案子还带了变体实验，让您能改一个条件，看看结果跟着变了没有。

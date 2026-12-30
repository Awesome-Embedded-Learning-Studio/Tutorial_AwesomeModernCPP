---
title: "内存安全"
sidebar_order: 1
---

# 内存安全

堆和栈上出的命案，咱们把它们归成了这几类。有解引用了空指针的，有释放之后还在用的，有同一块内存 free 了两次的，还有往缓冲区外面写的。它们是 C++ 崩溃里最常见也最致命的一批，咱们拿 ASAN 一抓一个准，您开了就能看见。

- [01 · 空指针解引用:崩得最明白的一案](01-null-deref.md)
- [02 · 悬垂指针:释放之后,指针还活着](02-use-after-free.md)
- [03 · 堆缓冲区溢出:多写一个没事,多写两个必死](03-heap-buffer-overflow.md)
- [04 · 同一块内存，我释放了两次:double free](04-double-free.md)
- [05 · 少了一对中括号：`unique_ptr<T>` 管住了 `new T[n]`](05-unique-ptr-owns-array.md)
- [06 · main 里开了个 40 MB 的数组，第一行都没跑到:栈装不下](06-huge-stack-array.md)
- [07 · 程序正常退出，100 个对象没人收：new 出来的内存没人释放](07-memory-leak.md)

未对齐访问的案子还得等开发板上的实测记录。

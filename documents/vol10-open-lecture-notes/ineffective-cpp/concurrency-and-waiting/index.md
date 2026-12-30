---
title: "并发与等待"
sidebar_order: 7
---

# 并发与等待

并发的开销藏在锁、切换和等待里，量不出来就优化不到。

- [一万个短任务，为什么每次开线程再 join 比直接算慢](28-thread-per-short-task.md)
- [四个线程排成一条队：持锁等待 IO 花了多少时间](29-lock-whole-function.md)
- [四个线程读同一份配置：各自打开文件，还需要互斥锁吗](30-read-file-under-mutex.md)
- [一个计数器，八个线程用 mutex 抢，换成 atomic 快 3.4 倍：核对结果，再比速度](31-mutex-vs-atomic-counter.md)
- [没有任务的时候，工作线程还在 100% 占 CPU：忙等和条件变量的代价](32-busy-wait-worker.md)

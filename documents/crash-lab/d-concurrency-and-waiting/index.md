---
title: "并发与等待"
sidebar_order: 4
---

# 并发与等待

咱们在并发与等待这一门类里收两种结局:进程被数据竞争给弄崩了，或者是所有的线程都在等、程序挂住了。前一种靠的是 TSan 抓现行，后一种靠的是 GDB 去看每个线程停在哪一把锁上。每案的配套代码都在仓库 `code/volumn_codes/crash-lab/` 下的独立目录里。

- [17 · 引用计数是原子的，可它护不住两个指针:shared_ptr 的数据竞争](17-shared-ptr-data-race.md)
- [18 · notify 来早了，wait 没听见:条件变量丢了唤醒](18-condvar-lost-wakeup.md)

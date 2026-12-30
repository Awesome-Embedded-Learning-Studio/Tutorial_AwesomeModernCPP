---
title: "空指针对 bad_alloc：分配失败 2 次，构造次数仍是 1"
description: "给全局标量 new 和 delete 接上 C 的 malloc 与 free。注入两次失败后，构造和析构次数仍各为 1。另一个进程故意漏掉 delete，LeakSanitizer 报出 4 字节。"
chapter: 17
order: 58
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存管理
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "默认启动对自定义入口：写出 6 字节，静态最小版只做 2 次系统调用"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 空指针对 bad_alloc：分配失败 2 次，构造次数仍是 1

这一篇是重读经典 C 系列的第五十八案，写给想在最小运行环境里给 C++ 对象分配空间的您。假如底下的分配函数只能用空指针表示失败，您写 `new Item` 也会收到空指针吗？换成 `new (std::nothrow) Item`，您又该怎么检查结果？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/58-minimal-allocator-new-delete/`。`pool.c` 用的是 C17，而 `replace.cpp` 用的是 C++17。咱们在目录里跑 `./run.sh`，用的是 GCC 16.2.1。下面摘出混合程序的部分编译选项：

```text
-O0 -g -fsanitize=address
```

咱们这回要用 libc、异常处理和泄漏检查器，上一案的最小入口没有提供这些支持，所以实验又回到了常规启动环境。

## 不用把电脑的内存耗光

`pool.c` 给 `malloc` 和 `free` 各包了一层。`allocate` 收到的请求如果是零字节，就按 1 字节的大小申请，遇到 `refuse_once()` 留下的标记则清掉标记并返回 `NULL`。这样每回咱们只拒绝紧接着的一次申请。纯 C 对照印出了 `C null=1`。

咱们让两个全局标量分配函数都调用同一个分配接口。下面摘的是 `replace.cpp` 里的实现：

```cpp
void* operator new(std::size_t n) {
    if (void* p = allocate(n))
        return p;
    throw std::bad_alloc{};
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
    return allocate(n);
}
```

普通版本要把分配失败时收到的空指针转成异常，您不能直接把空指针交回去。带 `std::nothrow_t` 的重载则把它原样返回。咱们把释放内存的操作集中在 `release` 里，由它调用底层的 `free`。您可以在源码里找到普通的 `operator delete`、带大小参数的版本和配对的 `nothrow` 版本，它们调用的都是 `release`。

## 拿构造次数检查失败发生在哪一步

构造 `Item` 时咱们把 `made` 加 1，析构时则把 `destroyed` 的值加 1。咱们正常执行一回 `new Item` 和 `delete item`，再分别拒绝一次普通分配和一次带 `nothrow` 的分配。实际得到的输出是：

```text
size=4 value=7
bad_alloc
nothrow null=1 made=1 destroyed=1
```

`bad_alloc` 是进入 `catch` 后咱们印的。下一回调用直接返回了空指针。两次失败都发生在申请存储空间的时候，所以构造函数都还没执行。这里 `Item()` 明确写了 `noexcept`，咱们没有拿构造函数本身抛异常的情形做实验。

## 一张表

| 调用 | 这回分配函数怎么答复 | 调用方的记录 |
|---|---|---|
| C 的 `allocate` | 人为拒绝 | 返回空指针 |
| `new Item` 后配 `delete` | 成功分配 4 字节 | 读到 7，构造和析构各 1 次 |
| 普通 `new Item` | 人为拒绝 | 捕获 `std::bad_alloc` |
| `new (std::nothrow) Item` | 人为拒绝 | 调用方得到空指针 `nullptr` |

## 这些差别提醒了什么

咱们数的是构造和析构的次数，分配的内存有没有归还还得另查。咱们第二回运行 C++ 程序时，脚本多传了一个参数，让 `leak_control` 丢掉 `new Item` 的结果，等函数返回了再显式调用 `__lsan_do_leak_check()`。下面是从 LeakSanitizer 报告里摘出的两行：

```text
Direct leak of 4 byte(s) in 1 object(s) allocated from:
SUMMARY: AddressSanitizer: 4 byte(s) leaked in 1 allocation(s).
```

脚本要等对照进程确实报出了泄漏才算测试通过。如果您改了分配接口，别只看正常分配的路径有没有报错，还得确认故意漏掉的那块内存能查出来。

::: warning
这里的全局替换会影响整个进程，而失败标记只适合单线程实验。咱们只验证了普通对齐的单个 `Item`，没有接管数组分配或超常对齐的重载，也没有实现供多线程使用的分配器。请您别把测试用的替换函数直接链接到业务程序里。
:::

## 参考

- [cppreference：可替换的 operator new 与非抛出重载](https://cppreference.cn/cpp/memory/new/operator_new)
- [cppreference：new 表达式的分配和初始化](https://cppreference.cn/cpp/language/new)
- [LLVM：LeakSanitizer 与 AddressSanitizer](https://clang.llvm.org/docs/LeakSanitizer.html)

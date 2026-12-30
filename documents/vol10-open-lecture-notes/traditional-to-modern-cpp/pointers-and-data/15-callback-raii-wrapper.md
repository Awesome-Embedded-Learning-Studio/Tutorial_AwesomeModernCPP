---
title: "手动注销对析构时注销：多收到 1 次回调，累加结果从 3 变成了 7"
description: "同一个 C 库只留 1 个注册位置。忘记注销后又收到 4，重复注册则失败。C++ 包装在作用域结束时用原函数和上下文注销，结果停在 3。"
chapter: 17
order: 15
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "函数指针加上下文对 Lambda：都算出 7，包装小闭包分配 0 次，包装大闭包分配 1 次"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 手动注销对析构时注销：多收到 1 次回调，累加结果从 3 变成了 7

这一篇是重读经典 C 系列的第十五案，写给手上已经有了 C 库，又想在 C++ 里用它的您。库允许传入的只有函数指针和上下文。咱们只想在 `listen` 执行期间接收读数 `3`。等函数返回了，库又发了一回 `4`，您还打算把它算进去吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/15-callback-raii-wrapper/`。请您在目录里跑 `./run.sh`。咱们用 GCC 16.2.1 的 C17 档把 `channel.c` 编成了目标文件。C 版的调用方是 `manual.c`，另一边是按 C++17 编译的 `subscription.cpp`。您看脚本里的两次链接，用的都是刚才编出来的 `channel.o`。`channel.h` 给 C++ 调用方保留了 C 的语言链接。这样咱们换掉的是调用方，注册和注销用的仍是同一个库实现。

小库只留了一个位置。`register_cb` 收到的函数指针和上下文都非空，而且位置还空着才会成功。`unregister_cb` 则要求您交回原来登记的函数和上下文。`emit` 同步调用已登记的函数，确实调用了就返回 `1`，而无人接收时返回 `0`。这些是咱们给实验选的行为，您手里的库未必也这样处理重复注册。

## C 版少调用一次注销会怎样

```c
static int listen(int* sum, int forget)
{
    if (!register_cb(add, sum)) return 0;
    int other = 0;
    int duplicate = register_cb(add, sum);
    int wrong = unregister_cb(add, &other);
    printf("C: duplicate=%d wrong_context=%d\n", duplicate, wrong);
    emit(3);
    if (forget) return 1;
    return unregister_cb(add, sum);
}
```

咱们特意拿同一个 `add` 又注册了一回，再拿另一个整数的地址试图注销。两回尝试都没能改动库里的登记，原来的 `sum` 仍能收到 `3`。回到 `main` 后咱们不管函数有没有注销，照样又发了一回 `4`：

```text
C: duplicate=0 wrong_context=0
C: forget=0 late=0 sum=3
C: duplicate=0 wrong_context=0
C: forget=1 late=1 sum=7
```

第二轮的 `late=1` 是 `emit(4)` 的返回值，说明库里还留着原来登记的两个指针。咱们刻意把 `sum` 定义在 `main` 里，迟来的调用仍能合法地写它。等程序印出了 `7`，`main` 才补做了注销。如果 `sum` 原来是 `listen` 自己的局部变量，实验就不能这样跑了。

## C++ 把成功注册的那一回交给谁

咱们把一次成功的注册交给 `Subscription`。构造对象的时候登记，析构时拿原来的 `add` 和 `sum_` 去注销。咱们用对象的生存期来管理这次注册，这就是 RAII 的用法。下面摘的是类里和登记有关的部分：

```cpp
explicit Subscription(int& sum) : sum_(&sum)
{
    if (!register_cb(add, sum_)) throw std::runtime_error("occupied");
}

~Subscription() { unregister_cb(add, sum_); }
Subscription(const Subscription&) = delete;
Subscription& operator=(const Subscription&) = delete;
```

为什么构造失败要报出来？咱们构造第二个对象时，传进去的明明是同一个 `sum`：

```cpp
Subscription active(sum);
try {
    Subscription duplicate(sum);
} catch (const std::runtime_error& e) {
    std::printf("C++: duplicate=%s\n", e.what());
}
int delivered = emit(3);
```

```text
C++: duplicate=occupied
C++: delivered=1 sum=3
C++: late=0 sum=3
```

第二回的注册失败了，构造函数抛了异常，`duplicate` 没能完成构造就退出了，所以不会执行它自己的析构函数。咱们把 `active` 定义在 `try` 外面，捕获异常后它的生存期还没结束，所以 `3` 送到了。等 `listen` 返回的时候才轮到 `active` 析构。您再发 `4` 时，库里已经找不到订阅者了。

如果失败了还让第二个对象像成功时那样正常构造，离开 `try` 的时候它就会调用注销。登记的函数和地址又都一样，库哪里分得出它要注销的是谁？配套也禁止了复制和移动。脚本试着写了 `Subscription copy = active`，G++ 给出的提示是 `use of deleted function`，您不能凭空复制出另一个也要负责注销的对象。

## 一张表

| 咱们走的路径 | 第二回注册 | `listen` 返回后再发 4 | 末尾的和 |
| --- | --- | --- | --- |
| C 手动注销 | 返回 0 | 没有调用 | 3 |
| C 提前返回漏掉注销 | 返回 0 | 又调用了 1 次 | 7 |
| C++ 局部对象负责注销 | 构造时报告 `occupied` | 没有调用 | 3 |

::: warning 这里注销和回调都在同一个线程里
咱们在同一个线程里调用 `emit`，等它返回的时候回调已经执行完了。如果您的库能从别的线程送来事件，就得查一查注销返回的那一刻，正在执行的回调有没有结束。库若只保证不再发起新的调用，您还要等已经开始的调用退出，才能销毁回调借用的上下文。
:::

## 这些差别提醒了什么

咱们给 C 库写包装时，值得把注册失败的路径也跑一回。您收到失败的消息之后，再发个事件看看原来的订阅有没有被误删。等出了作用域再发一回，才能确认该注销的时候确实注销了。至于回调要用的那个整数，包装类只借了地址，调用方得一直保管到注销完成的那一刻。

## 参考

- [cppreference：RAII](https://en.cppreference.com/w/cpp/language/raii.html)，对照构造失败和持有资源两条路径。
- [cppreference：抛出异常](https://en.cppreference.com/w/cpp/language/throw.html) 和 [析构函数](https://en.cppreference.com/w/cpp/language/destructor.html)，核对退出作用域时哪些对象要析构。

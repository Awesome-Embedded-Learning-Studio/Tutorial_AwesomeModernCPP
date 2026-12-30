---
title: "函数指针加上下文对 Lambda：都算出 7，包装小闭包分配 0 次，包装大闭包分配 1 次"
description: "C 版把累加器地址交给回调，C++17 版用引用捕获。8 字节和 1032 字节的闭包装进同一个 std::function 类型，构造期间分别观测到 0 次和 1 次普通 new。"
chapter: 17
order: 13
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - std_function
  - lambda
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "手写函数表和虚函数：从对象地址找到求面积的函数"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 函数指针加上下文对 Lambda：都算出 7，包装小闭包分配 0 次，包装大闭包分配 1 次

这一篇是重读经典 C 系列的第十三案，写给在回调接口里一路传着 `void* ctx` 的您。咱们要把两回收到的数累加到同一个变量里。改用带捕获的 Lambda 之后，调用处只剩下了一个整数，原来跟在函数指针旁边的地址去哪儿了？您也可以试写一版，让回调自己保管累加器的值，看看您该从哪儿取回结果。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/13-callback-to-lambda/`。您在目录里跑 `./run.sh`，咱们在 x86_64 上用的是 GCC 16.2.1。脚本按 C17 编译了 `context.c`，又按 C++17 编译了 `closure.cpp`。两边依次收到的都是 `3` 和 `4`。咱们还在 C++ 程序里替换了普通的全局 `operator new`，只在构造 `std::function` 的那一小段时间计数。这里开的是 `-O0`，咱们没量运行时间。

## C 的函数指针能告诉咱们加到哪里吗

```c
typedef void (*Callback)(void* ctx, int value);

static void visit(Callback cb, void* ctx)
{
    cb(ctx, 3);
    cb(ctx, 4);
}

static void add(void* ctx, int value)
{
    int* sum = ctx;
    *sum += value;
}
```

调用方定义了 `int sum = 0`，接着调用 `visit(add, &sum)` 得到了 `C: sum=7`。您顺着 `visit` 看，它只把收到的 `ctx` 原样交还给 `add`，用不着知道累加器的类型。可调用方得知道 `add` 要用的是 `int*`。要换个累加器的话，您只要换掉传进去的地址就行了，函数指针还是原来的那个。

## 引用捕获把地址放在了哪里

```cpp
void visit(const std::function<void(int)>& cb)
{
    cb(3);
    cb(4);
}
```

咱们在调用方定义了一个回调：

```cpp
auto small = [&sum](int n) { sum += n; };
```

Lambda 表达式产生的函数对象就叫闭包。方括号里的 `&sum` 让闭包在调用时能找到外面的累加器。咱们拿 `small` 构造包装器，交给 `visit` 的就是 `std::function<void(int)>`，不用额外传一份 `ctx` 了。您换个能装进同样包装器的闭包，`visit` 里的两次调用也不用改。

要是咱们直接把 `small` 交给普通函数指针呢？配套里有个对照：

```cpp
void (*plain)(int) = [](int n) { std::printf("plain=%d\n", n); };
plain(3);
```

上面的写法没有捕获外部变量，编译通过了，程序也印出了 `plain=3`。咱们再用 `-DTO_POINTER` 加上 `plain = small`，G++ 报了下面的错（略去文件位置）：

```text
error: cannot convert 'main()::<lambda(int)>' to 'void (*)(int)' in assignment
```

您看 `plain` 的签名，唯一的参数已经拿来传读数了，没地方指定这一回要改谁的 `sum`。C++17 里上面这个无捕获 Lambda 能转换成匹配的函数指针，带捕获的 `small` 没有这个转换。

## 把闭包放进 std::function 花了几次分配

咱们又写了一个 `large`，把装着 `256` 个整数的权重表按值捕获进来，给下标 `3` 和 `4` 的权重都设成一。`small` 和 `large` 各自累加完的总和相同，可 `large` 还保存了整张表。下面是配套里计数的范围：

```cpp
calls = 0;
measuring = true;
std::function<void(int)> cb(closure);
measuring = false;
visit(cb);
```

```text
small: closure=8 wrapper=32 new=0 sum=7
large: closure=1032 wrapper=32 new=1 sum=7
```

`wrapper` 两行印的都是 `32`，因为咱们量的是同一个 `std::function<void(int)>` 类型。第二个闭包自己就占了 `1032` 字节，光看包装器的 `sizeof` 可看不出另行申请的空间。调用和打印都放在了计数区间外，所以它们不计入结果。

## 一张表

| 写法 | 累加器放在哪里 | 谁把状态带到下一次调用 |
| --- | --- | --- |
| C 的 `add` | 调用方的 `sum` | `visit` 每回传回 `ctx` |
| `small` | 仍是外面的 `sum` | 闭包按引用捕获，本次构造包装器计到 0 次分配 |
| `large` | 外面的 `sum`，权重表则有副本 | 闭包还带着整张表，本次计到 1 次分配 |

::: warning 不能拿 8 和 1032 推出一个通用分界值
咱们数的是普通标量 `operator new` 的调用次数，其他的分配途径没统计。这里用的是本机的 libstdc++，咱们只在构造包装器的时候计数。闭包的大小也跟实现有关。您尤其要留意按引用捕获的变量。包装器即使复制了闭包，按引用捕获的 `sum` 仍由调用方保存，别让回调在累加器销毁后继续访问它的存储。
:::

## 试写：让两个回调各自累加

请您把累加器改成按值捕获，让 Lambda 每回更新并返回自己保存的和。要改动捕获的副本，咱们可以给 Lambda 加上 `mutable`。原来的包装器返回 `void`，咱们这回换成 `std::function<int(int)>`。请您直接调用包装器，记下它返回的和。调用过一回再复制原来的 `std::function`，给原件和副本各送入不同的数。您能让它们从复制时的和继续往下算，又不互相影响吗？改回引用捕获以后再比一比两边的结果。

## 这些差别提醒了什么

如果您能改 `visit`，让它直接接收闭包就行了。可要是回调来自已有的 C 库，库认的只有函数指针和 `void*`，咱们还得保留一个能把上下文交回去的入口。到了第十五案，咱们就继续用 C 的入口，看看注册之后该由谁来注销已经登记的回调。

## 参考

- [cppreference：Lambda 表达式](https://en.cppreference.com/w/cpp/language/lambda.html)，看捕获方式和转换成函数指针的条件。
- [cppreference：std::function 的构造](https://en.cppreference.com/w/cpp/utility/functional/function/function.html)，核对可调用对象如何交给包装器。

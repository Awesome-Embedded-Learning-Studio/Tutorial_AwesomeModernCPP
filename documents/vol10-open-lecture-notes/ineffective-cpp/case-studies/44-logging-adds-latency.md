---
title: "打开日志后平均用时约为原来的 80 倍，能从差值算出 fprintf 的开销吗？"
description: "同一份程序处理十万次请求，开日志和关日志的总用时比约为 80。开启日志时每个请求生成 21 条消息。去掉整行 fprintf 后，为什么不能把 84% 的差额都算给输出函数？"
chapter: 16
order: 44
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - lambda
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "日志关着，参数还是算了三千次：函数参数在调用之前求值"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 打开日志后平均用时约为原来的 80 倍，能从差值算出 fprintf 的开销吗？

咱们想知道一次请求的时间花在了哪里。您把日志关掉以后，拼消息的代码还会执行吗？咱们把参数代回宏定义，看看拼接表达式落在条件的哪一边。

## 一段看起来很合理的日志

配套代码放在了 `code/volumn_codes/ineffective-cpp/44-logging-adds-latency/`。咱们从 `ineffective.cpp` 里省去了开头的 8 行注释。请您留意 `enter` 旁边的原注释，上面写的是在 `if` 外面拼接。咱们把实参代回宏定义，查查这句注释说的对不对：

```cpp
#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

bool g_log = false;

#define LOG_INFO(msg)                                        \
    do {                                                     \
        if (g_log) {                                         \
            std::time_t t = std::time(nullptr);              \
            std::fprintf(stderr, "[%ld] %s\n", (long)t, (msg)); \
        }                                                    \
    } while (0)

std::string handle(int id) {
    std::string r = "req_" + std::to_string(id);
    LOG_INFO(("enter " + r).c_str());                         // 参数在 if 外面就拼好了
    int a = id * 2;
    LOG_INFO(("a=" + std::to_string(a)).c_str());
    int b = a + 7;
    LOG_INFO(("b=" + std::to_string(b)).c_str());
    std::string c = r + "_x";
    LOG_INFO(("c=" + c).c_str());
    int d = b * 3;
    LOG_INFO(("d=" + std::to_string(d)).c_str());
    std::string e = c + std::to_string(d);
    LOG_INFO(("e=" + e).c_str());
    for (int i = 0; i < 14; ++i) LOG_INFO(("step" + std::to_string(i) + "=" + e).c_str());
    LOG_INFO(("exit " + e).c_str());
    return e;
}
```

您把 `("enter " + r).c_str()` 代入 `(msg)`，能看到拼接表达式就在 `if (g_log)` 的花括号里。那行注释写反了。咱们可以在配套目录里用下面的命令查看展开结果，在输出里找 `enter` 附近的条件：

```bash
g++ -std=c++17 -E -P ineffective.cpp
```

预处理器替换的是源码里的记号，执行到了这个分支才会求值。咱们把日志关了以后，`handle` 自己需要的 `r` 还得生成，用来写日志的那次拼接却省掉了。

您在 `handle` 的源码里能数出 8 处 `LOG_INFO`。打开了日志以后，循环前的调用生成 6 条消息，循环里的同一处调用执行 14 次，加上末尾的 `exit`，咱们每次处理请求就要输出 21 条消息。如果咱们数到循环结束就停下来，才会少算最后一条而得到 20。

咱们用 g++ 加上 `-O2` 编译，开着 `-Wall -Wextra` 也没收到编译器的警告。原来那轮实验分别关闭和打开了日志，每次处理的都是同样的 10 万个请求。下面省去了末尾打印的最后一个请求结果：

```text
log off: 5383 us for 100000 requests (0.05 us/req)
log on : 431247 us for 100000 requests (4.31 us/req)
```

咱们关掉日志时每个请求平均用了 0.05 微秒，开着的时候用了 4.31 微秒。您用两次的总用时相除，得到的比值约为 80。

## 开着日志的 4.31 微秒花在哪

假如咱们把宏里调用 `fprintf` 的整行删掉，实参表达式也跟着删掉了。您再看旧实验里标为不输出的记录：

```text
log on (no fprintf): 69133 us (0.69 us/req)
```

咱们从上面的记录读到了 0.69 微秒。用前面的 4.31 减去 0.69，算出的差是 3.62 微秒，约占原来用时的 84%。您不能把整个差额都算给输出函数，日志参数的求值也一起省掉了。剩下的 0.69 微秒占 16%，咱们并没有单独量过拼接的时间。

您要数写入次数，请在源码副本里把两个 `main` 的请求数都改成 `100`。原版用的是 `ineffective.cpp`，另一版是后面要读的 `fixed.cpp`，它用回调生成了消息。咱们在 Linux 上用 GCC 16.2.1 的 C++17 档和 `-O2` 编译，把生成的两个程序分别命名为 `original` 和 `callback`。在可执行文件所在的目录里，咱们另外做了一轮跟踪：

```bash
for program in ./original ./callback; do
    strace -f -c -e trace=write -o /dev/stdout "$program" off 2>/dev/null
    strace -f -c -e trace=write -o /dev/stdout "$program" on 2>/dev/null
done
```

两版关闭日志时咱们都数到了 1 次 `write`，打开后各数到了 2101 次。多出来的 2100 次和这一百个请求的消息总数相同。您别忘了跟踪结果还包括程序印汇总的操作。要是您换了输出流或缓冲方式，额外的 `write` 次数未必和日志消息的条数相同。

## 换成回调，再把消息攒起来输出

咱们再读 `fixed.cpp`，看看消息是在哪儿生成的，又是在哪儿写出去的。下面是源码的节选，省去了其他日志、变量定义、计时和循环结束后输出剩余消息的部分。请您对照 `fputs` 所在的循环，核对源文件里一次写出的注释：

```cpp
template <class F>
void LOG_INFO(F make_msg) {
    if (g_log) g_buf.push_back(make_msg());                   // 开着才调 make_msg
}

std::string handle(int id) {
    std::string r = "req_" + std::to_string(id);
    LOG_INFO([&] { return "enter " + r; });                   // lambda 延迟拼接
    // ...
}

int main(int argc, char** argv) {
    g_log = argc > 1 && std::string(argv[1]) == "on";
    for (int i = 0; i < N; ++i) {
        last = handle(i);
        if (g_log && g_buf.size() > 1000) {                   // 攒够 1000 条一次写出
            for (auto& s : g_buf) std::fputs(s.c_str(), stderr);
            g_buf.clear();
        }
    }
}
```

这回咱们传给函数的是一个 Lambda，只有日志打开的时候才会调用 `make_msg()`。程序在每个请求结束后检查 `g_buf` 的大小，超过了 1000 条才进入输出分支。您算到第 48 个请求，容器里已经有了 1008 条消息。这里的循环会逐条调用 `fputs`，写完了才清空容器。注释里说的一次写出和代码不符。

咱们处理完十万次请求，末尾还留下了 336 条消息。配套程序在计时结束前逐条输出了它们，这回咱们没有再调用 `clear()`。

咱们回到十万次请求的旧实验。下面按 `fixed.cpp` 的记录整理了总时间和每次请求的平均时间，省去了中间的请求数和末尾的请求结果：

```text
log off: 5665 us (0.06 us/req)
log on : 319091 us (3.19 us/req)
```

您看关日志的两次结果，每次请求用的时间分别是 0.06 和 0.05 微秒。咱们不能拿前者去除原版开日志的用时，那样就混用了两份程序。开着日志的时候，回调版的均值是 3.19 微秒，而原版是 4.31 微秒。按两次的总时间计算，咱们看到用时减少了约四分之一。

您还记得删掉整行 `fprintf` 时算出的差额吗？咱们能从这次换回调的计时里看出那 3.62 微秒省了多少吗？咱们还改掉了时间戳和换行，输出的内容也不同。即使缓冲区里的消息已经超过了 1000 条，循环里的写入操作仍然是一条接着一条。只看原版和回调版都开日志时的耗时，您分不出每一处改动各省了多少。

## 追踪延迟去哪了

如果您要追查原来那约 80 倍的差距，可以保留同样的输入和消息格式，只换最后的输出动作。要是您还想测拼接本身，咱们就得把拼好的字符串交给一个能检查内容的接收方。

您要是只累加消息的长度，拼错了字符也可能得到相同的数字。编译器如果能直接算出字符串的长度，还可能把拼接的操作省掉。咱们可以让接收方逐字节核对内容，再查优化后的汇编里是不是保留了要测的操作。接收方本身也占了时间，比较时还得说明它做了哪些工作。

## 时间戳呢

原来的宏还会调用 `std::time(nullptr)` 取时间。咱们没给它单独计时，所以不能从前面的 0.69 微秒里读出一次取时间的成本。假如您让 1000 条消息共用一个时间戳，就得向读日志的人说明那是整批输出的时刻，不能拿它推算每条消息发生的时间。

## 关掉优化以后，用时怎么变了

咱们复测十万次请求时把 `stderr` 重定向到了 `/dev/null`。改用了 `-O0` 以后，两版开日志时花的时间都比各自的 `-O2` 版本长。咱们没有在两档下分别计量拼接和输出的占比。

## 原来的写法什么时候还能用

如果您要在进程异常退出前尽早看到一条报错，把消息留在程序自己的容器里就得考虑什么时候能写出去。咱们要是允许延迟输出，可以再试把多条消息拼成连续的内容交给输出函数，然后核对写入次数和实际收到的日志。

## 参考

- [std::fprintf](https://cppreference.cn/cpp/io/c/fprintf)，核对格式串和实参如何决定输出的内容。
- 咱们在讨论关闭日志以后参数是否求值时，也得区分普通函数的实参和宏展开以后放在条件里的表达式。

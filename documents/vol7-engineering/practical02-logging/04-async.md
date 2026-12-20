---
title: "快起来"
description: "把 greet 的日志交给后台线程：用条件变量证明调用返回和写出是两个时刻，队列满时 block、overrun_oldest、discard_new 各自的表现，提交与排空的实测数字，以及靠析构安全收尾"
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "读进来：用 yaml-cpp 读配置"
  - "写到哪里去"
related:
  - "spdlog 入门"
  - "写到哪里去"
---

# 快起来

[《写到哪里去》](03-sinks.md)里的记录器是同步的。调用 `logger.info(...)` 时，咱们要等符合条件的输出目标处理完消息才能往下走。要是文件写得慢，能不能让后台线程接手，主线程继续做自己的事？

可以。可您要是刚从 `info()` 返回就去读文件，能不能看到刚才发的消息呢？

## 示例工程在哪，怎么建

咱们用[异步日志示例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/04-async)里的 `greet` 做实验，依赖仍是 yaml-cpp 和 spdlog v1.17.0<RefLink :id="6" preview="spdlog v1.17.0 发布页" />。

构建还是前面几篇用过的命令，咱们在示例目录里跑：

```terminal
$ cmake -S . -B build
$ cmake --build build
```

::: warning 相对路径按工作目录找
`"greet.yaml"` 里没有目录，程序按工作目录找它，timing 实验写的 greet-sync.log 和 greet-async.log 也落在工作目录里。您在示例目录里跑，这些文件就在旁边。
:::

## 让后台线程等一等

咱们用 spdlog 的异步记录器 `async_logger`<RefLink :id="1" preview="spdlog README 中的异步日志示例" />。调用线程把消息交给一个有容量限制的队列，线程池里的工作线程从队列取消息，再交给 sink。用默认异步工厂创建线程池时，队列能装 8192 条消息，工作线程有一个<RefLink :id="4" preview="async.h 中的默认队列容量和线程数" />。

要是工作线程写得太快，您看输出时它可能已经写完了。为了把两个时刻分开，咱们给实验用的输出目标 `GateSink` 加个开关。工作线程拿到消息后，会执行下面的 `sink_it_`：

```cpp
void sink_it_(const spdlog::details::log_msg& msg) override {
    {
        std::lock_guard<std::mutex> lock(count_mutex_);
        ++entered_;
    }
    count_cv_.notify_all();

    // 闸门关着就在这里停下，后台线程卡住，队列那边随策略各自表现。
    std::unique_lock<std::mutex> lock(gate_mutex_);
    gate_cv_.wait(lock, [&] { return gate_open_; });
    lock.unlock();

    spdlog::memory_buf_t formatted;
    formatter_->format(msg, formatted);
    out_.write(formatted.data(), static_cast<std::streamsize>(formatted.size()));

    {
        std::lock_guard<std::mutex> lock2(count_mutex_);
        ++written_;
    }
    count_cv_.notify_all();
}
```

咱们让 `GateSink` 继承 `base_sink<std::mutex>`，在 `sink_it_` 里记两个数。取到消息时给 `entered_` 加一，调用 `out_.write` 返回后才给 `written_` 加一。两者之间，工作线程用条件变量等主线程调用 `open_gate()`。主线程也可以用 `wait_entered(n)` 和 `wait_written(n)` 等相应的计数达到 `n`。

实验用的异步 logger 咱们用一个小函数攒出来：

```cpp
std::shared_ptr<spdlog::logger> make_gate_logger(const std::string& name,
                                                 std::shared_ptr<GateSink> sink,
                                                 std::shared_ptr<spdlog::details::thread_pool> pool,
                                                 spdlog::async_overflow_policy policy) {
    auto logger = std::make_shared<spdlog::async_logger>(name, std::move(sink), pool, policy);
    logger->set_pattern("[%l] %v");
    logger->set_level(spdlog::level::info);
    return logger;
}
```

`async_logger` 的构造函数收四样东西：名字、sink、线程池、队列满时的策略<RefLink :id="2" preview="async_logger.h, async_logger 构造函数与 async_overflow_policy" />。线程池咱们在实验里自己建，`std::make_shared<spdlog::details::thread_pool>(队列容量, 线程数)`，容量和策略都归实验摆布。

## 调用返回和写出是两个时刻

咱们运行 `moments`，让主线程调用完 `info()` 才打开开关。要是 `info()` 得等后台写完才能返回，两个线程就会一直等对方。您看实际的输出：

```terminal
$ ./build/greet moments
[主线程] info() 交一条消息进队列
[主线程] info() 已经返回，此刻后台线程还没写出任何字
[主线程] 后台线程从队列取走了消息，卡在实验闸口
[info] 你好，这条消息走的是后台线程
[主线程] 闸口打开，后台把消息写出去了，实验结束
```

您读到第二行时，主线程已经从 `info()` 返回。到了第三行，主线程还确认了工作线程已经取走消息。等主线程打开开关，才有第四行带 `[info]` 的问候。

咱们能确定的是，调用返回时，后台**不一定**写完了。去掉实验用的开关，工作线程也可能在调用返回前就写完。程序要是中途崩溃，还没处理的消息就可能丢失。

## 队列满了，三种选择

队列是有限大的，后台线程写得慢、调用的人发得快，总有满的一刻。spdlog 把这一刻的处理权交给您挑，源码里的 `async_overflow_policy` 列了三档<RefLink :id="2" preview="async_logger.h, async_overflow_policy 三档注释" />：

| 策略             | 队列满时                             |
| ---------------- | ------------------------------------ |
| `block`          | 调用的人停在 `info()` 里等空位       |
| `overrun_oldest` | 把队列里最旧的消息顶出去，新消息进来 |
| `discard_new`    | 新消息直接不要                       |

咱们不挑的话，默认就是 `block`<RefLink :id="2" preview="async_logger.h, 默认 block" />。`async_factory` 用它，`async_factory_nonblock` 这个别名用的是 `overrun_oldest`<RefLink :id="4" preview="async.h, async_factory 与 async_factory_nonblock" />。

咱们把队列容量缩到 4，让工作线程取走第 1 条就停下来。发消息的线程叫生产者，它还要再发 9 条。

您可以把 `std::promise<void>` 看作一次通知。发送方调用 `set_value()`，接收方用配对的 `future` 等通知。下面的 `first_posted`、`fifth_returned` 和 `finished` 分别通知主线程，第 1、5、10 次调用已经返回。`go_future.wait()` 则让生产者等主线程同意继续。

```cpp
std::thread producer([&] {
    logger->info("第 1 条，生产者发出");
    first_posted.set_value();
    go_future.wait();
    for (int i = 2; i <= 10; ++i) {
        if (i == 6) {
            // 第 5 条的 info() 已经返回，第 6 条还没发出，此刻队列满着。
            fifth_returned.set_value();
        }
        logger->info("第 {} 条，生产者发出", i);
    }
    finished.set_value();
});
```

主线程等到 `wait_entered(1)` 返回，才通知生产者继续。您看，此时第 1 条已经离开队列，工作线程还不能写它。第 2 到第 5 条正好填满队列。

咱们跑 `greet block`，看队列满了调用的人等什么：

```terminal
$ ./build/greet block
[主线程] 第 5 条已返回，2 到 5 占满了队列的 4 个位置，队列满了
[主线程] block 策略下，第 6 条的 info() 要停在入队调用上等空位
[info] 第 1 条，生产者发出
[info] 第 2 条，生产者发出
[info] 第 3 条，生产者发出
[info] 第 4 条，生产者发出
[info] 第 5 条，生产者发出
[info] 第 6 条，生产者发出
[info] 第 7 条，生产者发出
[info] 第 8 条，生产者发出
[info] 第 9 条，生产者发出
[info] 第 10 条，生产者发出
[主线程] 等到空位再入队，10 条一条没丢
```

咱们收到 `fifth_returned` 的通知就打开开关。第 6 条如果在队列仍满时入队，就得等工作线程取走一条。有可能等生产者再运行时，空位已经有了。上面第二行说明的是策略，您从输出能核实的是 10 条消息都在，没量出第 6 次调用等了多久。

咱们再跑 `greet overrun`，队列满了新的把最旧的顶出去：

```terminal
$ ./build/greet overrun
[主线程] 10 条 info() 全部返回，生产者一条都没等
[info] 第 1 条，生产者发出
[info] 第 7 条，生产者发出
[info] 第 8 条，生产者发出
[info] 第 9 条，生产者发出
[info] 第 10 条，生产者发出
[主线程] 队列满了以后新的把最旧的顶出去，丢了 5 条
```

咱们换 `greet discard`，队列满了新的直接不要：

```terminal
$ ./build/greet discard
[主线程] 10 条 info() 全部返回，生产者一条都没等
[info] 第 1 条，生产者发出
[info] 第 2 条，生产者发出
[info] 第 3 条，生产者发出
[info] 第 4 条，生产者发出
[info] 第 5 条，生产者发出
[主线程] 队列满了以后新的直接不要，丢了 5 条
```

另两次实验里，咱们等 10 次调用全部返回才允许后台写出。生产者不用等队列空位。第 1 条已在工作线程手里，两次都保留了。您看后四行消息，`overrun_oldest` 留下了最近的 7 到 10，`discard_new` 留下了较早入队的 2 到 5。

如果您只看文件，可能不知道漏了多少消息。咱们从线程池的 `overrun_counter()` 和 `discard_counter()` 读出覆盖和丢弃的次数<RefLink :id="3" preview="thread_pool-inl.h 的两个计数器" />。两次实验各少了 5 条。

<LoggingLab mode="queue" />

面板用 6 个位置模拟排队，和程序里的 4 个位置不同。您把每轮写出调到 0，让队列装满，再恢复写出，就能从序号看出后台接下来会写哪条。

## 提交和排空，分开量

咱们用 `greet timing` 往两个文件里各写 8000 条消息，两边都用打开开关的 `GateSink`。同步版本在调用线程里写。异步版本的队列有 8192 个位置，能装下全部消息。您看异步的两个读数，它们从同一个起点计时，分别读到所有调用返回和 `wait_written(8000)` 返回为止。

```terminal
$ ./build/greet timing
同步：交齐加写齐 8000 条，用了 2 毫秒
异步提交：8000 条 info() 全部返回，用了 3 毫秒
异步排空：等后台把队列写完，同一只表走到 3 毫秒
```

这次同步用了 2 毫秒，异步光是提交就用了 3 毫秒。您可能会问，后两行都是 3 毫秒，难道主线程完全没等？咱们显示的是整数毫秒，两个读数相同，分辨不出其间还隔了多久。

咱们在 `out_.write` 返回后计数，数据还有可能留在文件流的缓冲区里。实验没有计入关闭文件的时间，也没有测数据何时持久保存。换一个输出目标，或是换成您工程里的消息量，花的时间都可能变。

## 收尾：析构替您把队列排空

再回到 `greet 小明`。您看这次建记录器的代码，用的是普通文件 sink，实验里的开关和计数器都不用了。

```cpp
spdlog::init_thread_pool(64, 1);
auto logger =
    spdlog::basic_logger_mt<spdlog::async_factory>("greet", "greet.log", true);
logger->set_pattern("[%l] %v");
logger->set_level(spdlog::level::debug);

logger->debug("正在读配置 greet.yaml");
```

咱们把全局线程池设成一个工作线程，队列容量 64。`async_factory` 使用 `block` 策略，最后的 `true` 让文件在打开时清空。

咱们拿坏配置直接跑，退出码是 1，日志一条不少地落在了 greet.log 里：

```terminal
$ ./build/greet 小明
$ echo $?
1
$ cat greet.log
[debug] 正在读配置 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
```

您从文件里能看到两行日志，但光凭输出没法判断它们是在 `main` 返回前还是返回后写的。程序正常退出时，线程池的析构函数把终止消息放到队尾，再调用 `join()` 等待工作线程退出<RefLink :id="3" preview="thread_pool-inl.h 中的终止消息和 join" />。咱们只有一个工作线程，它得处理完前面还在排队的消息，才能读到终止消息。

还有一层保险，咱们在 async.h 的注释里读到的：队列里的每条消息都带着发出它的 logger 的 `shared_ptr`，就算您把手里那个指针放掉了，logger 也要等自己的消息全部处理完才真正析构<RefLink :id="4" preview="async.h, 队列消息持有 logger 的 shared_ptr" />。

咱们修好配置再跑一遍，问候打完 main 就返回，您往 greet.log 里看，该有的都有：

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明
你好，小明！
你好，小明！
[主线程] 日志全交给了后台队列，main 就要返回，收尾交给析构
$ echo $?
0
$ cat greet.log
[debug] 正在读配置 greet.yaml
[info] 问候 2 次完成
```

::: warning flush 返回不代表刷完了
您调用异步记录器的 `flush()`，它把刷新请求交给队列，后台线程取到请求才会调用目标的 `flush()`<RefLink :id="5" preview="async_logger-inl.h 的 flush_ 和 backend_flush_" />。请求也受队满策略影响，可能等空位，也可能丢失。咱们实验里的计数只跟踪写入操作，不能拿来判断刷新是否完成。
:::

::: warning 线程池要活到什么时候
自己创建线程池时，您得让它活到所有生产者停止提交之后。异步记录器只持有线程池的弱引用<RefLink :id="2" preview="async_logger.h 中的 thread_pool_" />。咱们在计时实验中把文件流声明在外层，等内层线程池销毁、工作线程退出后，才让文件流销毁。
:::

## 参考资料

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Gabi Melman"
    title="spdlog: Fast C++ logging library"
    publisher="GitHub"
    chapter="README"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/README.md"
  />
  <ReferenceItem
    :id="2"
    author="Gabi Melman"
    title="spdlog 源码"
    publisher="GitHub"
    chapter="include/spdlog/async_logger.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/async_logger.h"
  />
  <ReferenceItem
    :id="3"
    author="Gabi Melman"
    title="spdlog 源码"
    publisher="GitHub"
    chapter="include/spdlog/details/thread_pool-inl.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/details/thread_pool-inl.h"
  />
  <ReferenceItem
    :id="4"
    author="Gabi Melman"
    title="spdlog 源码"
    publisher="GitHub"
    chapter="include/spdlog/async.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/async.h"
  />
  <ReferenceItem
    :id="5"
    author="Gabi Melman"
    title="spdlog 源码"
    publisher="GitHub"
    chapter="include/spdlog/async_logger-inl.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/async_logger-inl.h"
  />
  <ReferenceItem
    :id="6"
    author="Gabi Melman"
    title="Release v1.17.0"
    publisher="GitHub Releases"
    :year="2026"
    url="https://github.com/gabime/spdlog/releases/tag/v1.17.0"
  />
</ReferenceCard>

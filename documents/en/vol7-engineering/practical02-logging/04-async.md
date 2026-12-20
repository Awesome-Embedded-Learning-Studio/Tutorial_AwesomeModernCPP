---
title: "Speeding it up"
description: "Handing greet's logs to a background thread: a condition variable proves that the call returning and the write are two separate moments, how block, overrun_oldest, and discard_new each behave when the queue is full, measured numbers for submission and draining, and a safe shutdown through destruction"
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
  - "Reading it in: reading config with yaml-cpp"
  - "Where the logs go"
related:
  - "Getting started with spdlog"
  - "Where the logs go"
translation:
  source: documents/vol7-engineering/practical02-logging/04-async.md
  source_hash: 325b85811935cab104a33d3ba16e615fb892dcddead7226e6bd9415db6df8e59
  translated_at: '2026-12-20T14:45:02+00:00'
  engine: deepseek-flash
  token_count: 3600
---

# Speeding it up

The logger in [Where the logs go](03-sinks.md) is synchronous. When we call `logger.info(...)`, we wait for the matching output target to finish handling the message before we move on. If writing the file is slow, can we let a background thread take over while the main thread carries on with its own work?

Yes. But if you read the file right after `info()` returns, will the message you just sent show up?

## Where the example project lives and how to build it

We'll experiment with the `greet` in the [async logging example](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/04-async); the dependencies are still yaml-cpp and spdlog v1.17.0<RefLink :id="6" preview="the spdlog v1.17.0 release page" />.

The build uses the same commands as the earlier articles; we run them in the example directory:

```terminal
$ cmake -S . -B build
$ cmake --build build
```

::: warning Relative paths are resolved from the working directory
`"greet.yaml"` has no directory in it, so the program looks for it in the working directory; the greet-sync.log and greet-async.log files written by the timing experiment also land in the working directory. If you run from the example directory, these files are right next to you.
:::

## Making the background thread wait

We'll use spdlog's asynchronous logger `async_logger`<RefLink :id="1" preview="the async logging example in the spdlog README" />. The calling thread hands each message to a queue with a capacity limit; a worker thread in the thread pool takes messages from the queue and passes them to the sink. When we create the thread pool with the default async factory, the queue holds 8192 messages and there is one worker thread<RefLink :id="4" preview="the default queue capacity and thread count in async.h" />.

If the worker thread writes fast enough, it may have finished by the time you look at the output. To separate the two moments, we'll add a switch to the experiment's output target, `GateSink`. After the worker thread gets a message, it runs the `sink_it_` below:

```cpp
void sink_it_(const spdlog::details::log_msg& msg) override {
    {
        std::lock_guard<std::mutex> lock(count_mutex_);
        ++entered_;
    }
    count_cv_.notify_all();

    // With the gate closed we stop here: the background thread is stuck, and the queue side behaves according to its policy.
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

We'll have `GateSink` inherit from `base_sink<std::mutex>` and record two counters in `sink_it_`. When it takes a message, it increments `entered_`; it increments `written_` only after the call to `out_.write` returns. In between, the worker thread waits on a condition variable for the main thread to call `open_gate()`. The main thread can also call `wait_entered(n)` and `wait_written(n)` to wait for the corresponding counter to reach `n`.

We put the experiment's async logger together with a small function:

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

The `async_logger` constructor takes four things: a name, a sink, a thread pool, and the policy for a full queue<RefLink :id="2" preview="async_logger.h, the async_logger constructors and async_overflow_policy" />. We create the thread pool ourselves in the experiment with `std::make_shared<spdlog::details::thread_pool>(queue capacity, thread count)`, so the capacity and the policy are both under the experiment's control.

## The call returning and the write happening are two moments

We run `moments` and let the main thread open the gate only after `info()` has returned. If `info()` had to wait for the background write to finish before it returned, the two threads would wait on each other forever. Here is the actual output:

```terminal
$ ./build/greet moments
[主线程] info() 交一条消息进队列
[主线程] info() 已经返回，此刻后台线程还没写出任何字
[主线程] 后台线程从队列取走了消息，卡在实验闸口
[info] 你好，这条消息走的是后台线程
[主线程] 闸口打开，后台把消息写出去了，实验结束
```

By the time you read the second line, the main thread has already returned from `info()`. By the third line, the main thread has also confirmed that the worker thread has taken the message. Only after the main thread opens the gate does the fourth line appear, the greeting carrying `[info]`.

What we can be sure of is that when the call returns, the background thread **may not** have finished writing. Even without the experiment's switch, the worker thread might finish writing before the call returns. If the program crashes partway through, messages that haven't been processed yet can be lost.

## When the queue is full, three choices

The queue is finite. If the background thread writes slowly and callers send quickly, it will fill up at some point. spdlog leaves the choice of what to do at that moment to you; `async_overflow_policy` in the source lists three options<RefLink :id="2" preview="async_logger.h, the three async_overflow_policy comments" />:

| Policy           | When the queue is full                                |
| ---------------- | ----------------------------------------------------- |
| `block`          | The caller stops in `info()` and waits for a free slot |
| `overrun_oldest` | Pushes the oldest message out of the queue and lets the new one in |
| `discard_new`    | Drops the new message outright                        |

If we don't pick, the default is `block`<RefLink :id="2" preview="async_logger.h, default block" />. `async_factory` uses it; the alias `async_factory_nonblock` uses `overrun_oldest`<RefLink :id="4" preview="async.h, async_factory and async_factory_nonblock" />.

We shrink the queue capacity to 4 and have the worker thread take message 1 and then stop. The thread sending messages is called the producer, and it has 9 more to send.

You can think of `std::promise<void>` as a one-time notification. The sender calls `set_value()`, and the receiver waits for the notification on the paired `future`. `first_posted`, `fifth_returned`, and `finished` below notify the main thread that the 1st, 5th, and 10th calls have returned. `go_future.wait()` makes the producer wait for the main thread's permission to continue.

```cpp
std::thread producer([&] {
    logger->info("第 1 条，生产者发出");
    first_posted.set_value();
    go_future.wait();
    for (int i = 2; i <= 10; ++i) {
        if (i == 6) {
            // The info() for message 5 has returned and message 6 is not out yet; the queue is full at this point.
            fifth_returned.set_value();
        }
        logger->info("第 {} 条，生产者发出", i);
    }
    finished.set_value();
});
```

The main thread waits for `wait_entered(1)` to return before telling the producer to continue. As you can see, message 1 has already left the queue at that point, but the worker thread still can't write it. Messages 2 through 5 fill the queue exactly.

We run `greet block` to see what the caller waits for when the queue is full:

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

We open the gate as soon as the `fifth_returned` notification arrives. If message 6 is enqueued while the queue is still full, it has to wait for the worker thread to take one message out. It's possible that a free slot is already there by the time the producer runs again. The second line above states the policy; what you can verify from the output is that all 10 messages are present. We didn't measure how long the 6th call waited.

Then we run `greet overrun`: when the queue is full, a new message pushes the oldest one out:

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

We switch to `greet discard`, where a new message is simply dropped once the queue is full:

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

In the other two experiments, we wait for all 10 calls to return before allowing the background to write. The producer doesn't wait for a free slot. Message 1 is already in the worker thread's hands and is kept in both. Look at the last four message lines: `overrun_oldest` kept the recent ones, 7 through 10, while `discard_new` kept 2 through 5, the ones enqueued earlier.

If you only look at the file, you may not know how many messages were lost. We read the overwrite and discard counts from the thread pool's `overrun_counter()` and `discard_counter()`<RefLink :id="3" preview="the two counters in thread_pool-inl.h" />. The two experiments each lost 5 messages.

<LoggingLab mode="queue" />

The panel simulates the queue with 6 slots, different from the program's 4. Set the writes per round to 0 to fill the queue, then resume writing, and you can tell from the sequence numbers which message the background will write next.

## Submitting and draining, measured separately

With `greet timing` we write 8000 messages to each of two files, both through the `GateSink` with its gate. The synchronous version writes in the calling thread. The asynchronous version's queue has 8192 slots, enough for all the messages. Look at the two readings for the asynchronous version: they start from the same point and run until all calls have returned and until `wait_written(8000)` returns, respectively.

```terminal
$ ./build/greet timing
同步：交齐加写齐 8000 条，用了 2 毫秒
异步提交：8000 条 info() 全部返回，用了 3 毫秒
异步排空：等后台把队列写完，同一只表走到 3 毫秒
```

This run took 2 milliseconds synchronously, and the asynchronous version spent 3 milliseconds on submission alone. You might wonder: both of the last two lines read 3 milliseconds, so did the main thread not wait at all? We're displaying whole milliseconds; two equal readings can't resolve how much time sat in between.

We count after `out_.write` returns, so the data may still be sitting in the file stream's buffer. The experiment doesn't include the time to close the file, and it doesn't measure when the data is persisted. Change the output target, or change the message volume to match your own project, and the time may change.

## Wrapping up: destruction drains the queue for you

Back to `greet 小明`. Look at the code that creates the logger this time: it uses an ordinary file sink, and the experiment's gate and counters are gone.

```cpp
spdlog::init_thread_pool(64, 1);
auto logger =
    spdlog::basic_logger_mt<spdlog::async_factory>("greet", "greet.log", true);
logger->set_pattern("[%l] %v");
logger->set_level(spdlog::level::debug);

logger->debug("正在读配置 greet.yaml");
```

We set the global thread pool to one worker thread with a queue capacity of 64. `async_factory` uses the `block` policy, and the final `true` truncates the file when it opens.

We run with the broken config straight away: the exit code is 1, and every log line landed in greet.log:

```terminal
$ ./build/greet 小明
$ echo $?
1
$ cat greet.log
[debug] 正在读配置 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
```

The file shows two log lines, but the output alone can't tell us whether they were written before `main` returned or after. On a normal exit, the thread pool's destructor puts a termination message at the tail of the queue, then calls `join()` to wait for the worker thread to exit<RefLink :id="3" preview="the termination message and join in thread_pool-inl.h" />. We have just one worker thread, so it has to get through the messages still queued ahead of it before it can reach the termination message.

There's one more layer of protection, which we read in a comment in async.h: every message in the queue carries a `shared_ptr` to the logger that emitted it. Even if you drop the pointer you hold, the logger isn't really destroyed until all its messages have been processed<RefLink :id="4" preview="async.h, queue messages hold the logger's shared_ptr" />.

We fix the config and run once more: the greeting is printed, main returns right after, and when you look in greet.log, everything that should be there is there:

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

::: warning A flush returning doesn't mean the flush is finished
When you call `flush()` on the asynchronous logger, it hands the flush request to the queue, and the background thread calls the target's `flush()` only when it picks up the request<RefLink :id="5" preview="flush_ and backend_flush_ in async_logger-inl.h" />. The request is subject to the full-queue policy too: it may wait for a free slot, or it may be lost. The counters in our experiment track write operations only, so they can't tell you whether a flush has completed.
:::

::: warning How long the thread pool needs to live
When you create the thread pool yourself, you have to keep it alive until all producers have stopped submitting. The asynchronous logger holds only a weak reference to the thread pool<RefLink :id="2" preview="thread_pool_ in async_logger.h" />. In the timing experiment we declare the file stream in an outer scope, so it is destroyed only after the inner thread pool has been destroyed and the worker thread has exited.
:::

## References

<ReferenceCard title="References">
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
    title="spdlog source code"
    publisher="GitHub"
    chapter="include/spdlog/async_logger.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/async_logger.h"
  />
  <ReferenceItem
    :id="3"
    author="Gabi Melman"
    title="spdlog source code"
    publisher="GitHub"
    chapter="include/spdlog/details/thread_pool-inl.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/details/thread_pool-inl.h"
  />
  <ReferenceItem
    :id="4"
    author="Gabi Melman"
    title="spdlog source code"
    publisher="GitHub"
    chapter="include/spdlog/async.h"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/async.h"
  />
  <ReferenceItem
    :id="5"
    author="Gabi Melman"
    title="spdlog source code"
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

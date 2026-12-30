---
title: "全局单例 Logger，测试之间互相污染：去掉单例后初始化和清理交给谁"
description: "测试 1 关掉 Logger，测试 2 想用默认设置打印时，读到的仍是关闭状态。两个测试各自构造局部对象后，日志能否恢复？用构造、打印和析构的输出核对。"
chapter: 16
order: 35
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "创建 Config 的链式调用里，哪一步真的创建了对象？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 全局单例 Logger，测试之间互相污染：去掉单例后初始化和清理交给谁

您单独运行打印日志的测试，屏幕上能看到打印的内容。咱们把另一个测试排在它前面，让它们在同一个进程里跑完了再看输出。同样的打印语句怎么没动静了？

## 一段看起来很合理的单例

配套代码放在了 `code/volumn_codes/ineffective-cpp/35-global-singleton-test-isolation/`。咱们比较 `singleton/` 和 `explicit/` 两版。下面从 `singleton/logger.h` 里省去了 4 行注释，请您找找哪里给 `enabled_` 设了初值：

```cpp
#pragma once
#include <cstdio>
#include <string>

class Logger {
public:
    static Logger& instance() {
        static Logger l;
        return l;
    }
    void log(const std::string& s) {
        if (enabled_) std::printf("[log] %s\n", s.c_str());
    }
    void enable(bool e) { enabled_ = e; }

private:
    Logger() { std::printf("Logger created\n"); }
    ~Logger() { std::printf("Logger destroyed\n"); }
    bool enabled_ = true;
};
```

`singleton/suite.cpp` 写了两个测试，咱们让它们都跑在同一个进程里：

```cpp
int test_logger_can_be_silenced() {
    Logger::instance().enable(false);
    Logger::instance().log("test1: should not print");
    return 0;
}

int test_logger_prints_by_default() {
    Logger::instance().log("test2: SHOULD print, but test1 turned it off");
    return 0;
}

int main() {
    test_logger_can_be_silenced();
    test_logger_prints_by_default();
    return 0;
}
```

咱们用 g++ 加上 `-O2` 编译，再运行生成的程序。屏幕上只出现了两行：

```text
Logger created
Logger destroyed
```

`test2` 那行该打的日志没了。`-Wall -Wextra` 咱们编译时都开着，偏偏一个警告都没等到。

## 状态留在全局

咱们头一回调用 `instance()` 时，函数里的 `static Logger l` 才开始构造。此后每回拿到的都是它的引用。`test1` 调用 `enable(false)` 改了 `enabled_`，等到 `test2` 调用 `log` 的时候，读到的还是 `false`。

您可以在副本里单独运行后一个测试，看看日志里有没有您要的文字。咱们把两个测试放在同一进程里按原顺序跑，前一个测试结束了，日志开关却还保持着它改过的值。

## 生命周期也不归咱们管

咱们这回从 `main` 返回以后，才看到了 `Logger destroyed`。要是您想让后一个测试重新打开日志，可以显式调用它的 `enable(true)`。可哪个测试要是忘了恢复开关，接下来的测试就又得看它留下的状态。

## 修法：谁用谁造

咱们把构造和析构都改成公开的，让测试自己决定什么时候创建 `Logger`。下面摘的是 `explicit/logger.h` 里的类定义：

```cpp
class Logger {
public:
    Logger() { std::printf("Logger created\n"); }
    ~Logger() { std::printf("Logger destroyed\n"); }
    void log(const std::string& s) {
        if (enabled_) std::printf("[log] %s\n", s.c_str());
    }
    void enable(bool e) { enabled_ = e; }

private:
    bool enabled_ = true;
};
```

咱们看 `explicit/suite.cpp`，每个测试自己造一个新的：

```cpp
int test_logger_can_be_silenced() {
    Logger l;
    l.enable(false);
    l.log("test1: should not print");
    return 0;
}

int test_logger_prints_by_default() {
    Logger l;
    l.log("test2: should print");
    return 0;
}
```

咱们跑一遍的输出是：

```text
Logger created
Logger destroyed
Logger created
[log] test2: should print
Logger destroyed
```

这回您在 `test2` 的日志前能看到第二次构造。咱们在每个测试里都定义了局部对象，退出各自的作用域时就会析构，关闭开关的操作也只影响当前对象。

## 那生产代码里全局只要一份怎么办

下面是调用端的示意，您在配套测试里找不到 `Server` 的定义。咱们假设它的构造函数接收并保存 `Logger&`，不复制传进来的对象。您得保证它使用引用的时候，原来的 `logger` 还活着：

```cpp
int main() {
    Logger logger;
    Server server(logger);
    server.run();
}
```

咱们让 `main` 决定整段服务运行期间要用几个 `Logger`，再把对象的引用传给 `Server`。只要 `Server` 用的是传进来的对象，您在测试里就可以给它传一个新的 `Logger`。要换成另一种实现的话，咱们还得让 `Server` 接受两边都实现的接口。

## -O0 也一样

咱们用 `-O0` 和 `-O2` 分别编译，单例版在两档下的输出都和前面那次相同。局部对象版也复现了自己的输出。您可以数一数单例版和局部对象版里的构造和析构各出现了几次。

## 原来的写法什么时候还能用

咱们会看测试要不要改动共享的对象。只读的常量表可以让各处共用。可这里的一个测试关掉了日志，另一个要用默认的设置，您让它们各自构造 `Logger`，就不用为了恢复开关去约定测试顺序。

## 参考

- [cppreference：静态局部变量](https://en.cppreference.com/w/cpp/language/storage_duration.html#Static_block_variables)，核对 C++11 起并发初始化的保证。初始化完成后怎样读写开关是另一个问题。

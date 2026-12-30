---
title: "让 connect 返回 Connected，为什么不能直接在 Connection 上调 send？"
description: "连接前发送和关闭后再发送都能编译，运行时 send 返回 false，调用方却忽略了它。改让 connect 返回 Connected 后，直接在 Connection 上调用 send 就编不过了。关闭后还能做什么，要另看对象的状态。"
chapter: 16
order: 39
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "给 open 的六个布尔参数再加一个必填开关，为什么得改十二处调用？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 让 connect 返回 Connected，为什么不能直接在 Connection 上调 send？

咱们给连接类写了 `connect`、`send` 和 `close`。假如您拿到对象就调 `send`，您会在编译时收到诊断，还是等程序运行了才能看出来？

## 连接前就发送消息

配套代码放在了 `code/volumn_codes/ineffective-cpp/39-call-order-contract/`。咱们从 `runtime/` 里的运行时检查读起，再看 `typed/` 改了什么返回类型。下面是 `runtime/connection.h` 的声明和实现，省去了文件开头的 4 行说明：

```cpp
#pragma once
#include <cstdio>
#include <string>

class Connection {
public:
    bool connect(const std::string& addr) {
        if (connected_) { std::printf("already connected\n"); return false; }
        addr_ = addr;
        connected_ = true;
        std::printf("connected to %s\n", addr.c_str());
        return true;
    }
    bool send(const std::string& msg) {
        if (!connected_) { std::printf("send before connect: SILENT FAILURE\n"); return false; }
        std::printf("sent %s\n", msg.c_str());
        return true;
    }
    bool close() {
        if (!connected_) { std::printf("close before connect\n"); return false; }
        connected_ = false;
        std::printf("closed\n");
        return true;
    }

private:
    bool connected_ = false;
    std::string addr_;
};
```

请您在 `runtime/callers.cpp` 里找两次 `send`，看看调用时连接分别处于什么状态：

```cpp
Connection c;
c.send("hello");           // 顺序错了，编译器不报，运行时返回 false，没人检查
c.connect("localhost");
c.close();
c.send("again");           // 关了再发，还是静默失败
```

咱们给 g++ 加了 `-O2` 开启优化，编译运行后看到的是下面四行：

```text
send before connect: SILENT FAILURE
connected to localhost
closed
send before connect: SILENT FAILURE
```

咱们在屏幕上看到了两次发送失败的提示，程序的退出码却是 0。编译时咱们开了 `-Wall -Wextra`，也没收到顺序错误的警告。

## 顺序在哪

您在 `send` 里能找到对 `connected_` 的检查。可到了编译器检查调用的时候，咱们手里的 `c` 已经具备 `send` 这个成员了，您写在 `connect` 前面也能编译。

咱们试着跟一回 `c.send("hello")`。没有连接的时候，函数印出提示并返回了 `false`。调用方忽略了这个值，接着就去连接了，刚才的消息却没有重发。

您再看 `close()` 后面的发送。`connected_` 又变成了 `false`，可 `c` 的类型和关闭前一样。咱们还能写出同样的调用，也就得再次检查它的返回值。

## 修法：用类型表达状态

如果咱们从 `Connection` 里去掉 `send`，调用方该找谁发送消息呢？请您看 `typed/connection.h` 里的两个类。`connect` 返回的是 `Connected`，发送和关闭都写成了它的成员。下面只摘出有关的声明。您在配套的 `Connection` 里还能看到公开的 `send_impl` 和 `close_impl`，`Connected` 最后调用的就是它们。咱们这里只限制了 `send` 和 `close` 的使用范围，调用方仍然能直接调用公开的实现函数：

```cpp
class Connection;

class Connected {
public:
    Connected(Connected&&) = default;
    Connected(const Connected&) = delete;
    bool send(const std::string& msg);
    bool close();

private:
    friend class Connection;
    explicit Connected(Connection& c) : c_(c) {}
    Connection& c_;
};

class Connection {
public:
    Connected connect(const std::string& addr);
    // 没有 send，没有 close
private:
    bool connected_ = false;
    std::string addr_;
};
```

请您看 `Connected` 的私有构造函数，参数是对 `Connection` 的引用。咱们在 `Connected` 里把 `Connection` 声明为友元，所以 `Connection::connect` 可以调用这个构造函数。

咱们在 `typed/callers.cpp` 里把返回值存进 `conn`。请您留意 `c_` 的类型，它是对 `Connection` 的引用。使用 `conn` 的时候，原来的 `c` 必须还活着：

```cpp
Connection c;
auto conn = c.connect("localhost");
conn.send("hello");
conn.close();
```

请您把 `typed/callers.cpp` 里 `c.send("hello")` 前面的注释符去掉，咱们重新编译后得到的诊断是：

```text
error: 'class Connection' has no member named 'send'
```

诊断指的是 `Connection` 上没有 `send`。可您拿到了 `conn` 以后，还能再拿一个对象操作同一条连接吗？为了解答这个问题，咱们得回到 `Connected` 的声明。类里删掉了拷贝构造函数。这样就不能直接复制这个对象了，可它保留了移动构造函数。如果您用 `std::move(conn)` 构造另一个 `Connected`，新对象和 `conn` 的成员 `c_` 仍然都引用原来的 `c`。

咱们再调一次 `c.connect`，类型版就会改写 `c` 里的连接地址。您用旧的 `conn` 访问这个对象，看到的也是更新以后的连接。

## close 之后呢

请您恢复 `c.send` 前的注释，只取消 `conn.send("again")` 前面的注释。和文件里那行注释的说法不同，咱们调用了 `conn.close()`，后面的 `conn.send("again")` 仍然能通过编译。您沿着 `send_impl` 往下看，关闭后的调用会返回 `false`。

如果把 `close` 改成右值限定的 `close() &&`，调用处就得写成 `std::move(conn).close()` 这样的形式。这里咱们只改变了调用表达式，`conn` 的类型没变。您再用这个名字调用 `send`，编译器仍然不会因为前面调用过了 `close` 就拒绝它。

## 要是还得重新连接呢

假如您只允许曾经连接过的对象重连，咱们可以在 `runtime/` 版的 `Connection` 里新增 `reconnect()`，再检查 `Connection` 保存的连接历史。调用方还得处理没连过就要求重连的失败。

换个设计的话，咱们可以让 `Connected::close()` 返回一个 `Closed` 对象，再给 `Closed` 提供返回 `Connected` 的 `reconnect()`。这样您拿到关闭结果就知道该在哪里找重连操作。至于关闭前拿到的 `Connected` 对象 `conn` 还能不能继续发送，咱们仍然得检查底下的连接状态。

## -O0 也一样

咱们把 `-O0` 下的结果和 `-O2` 对照过。`runtime/` 版仍然打印了两次失败提示，而在 `typed/` 版里，请您重新注释掉 `conn.send("again")`，只启用连接前的 `c.send("hello")`。两档优化下咱们都会看到找不到 `Connection::send` 的诊断。

## 原来的写法什么时候还能用

要是您设计的接口允许发送时自动建立连接，您直接调 `send` 就很自然。咱们这个例子要求调用方明确连接，才把发送操作放到了 `Connected` 上。至于对端在发送前断开了连接，光看类型可判断不了，您还得处理发送失败的返回值。

## 参考

- [cppreference：std::move](https://en.cppreference.com/w/cpp/utility/move.html)，核对转换表达式与实际调用移动构造函数的区别。

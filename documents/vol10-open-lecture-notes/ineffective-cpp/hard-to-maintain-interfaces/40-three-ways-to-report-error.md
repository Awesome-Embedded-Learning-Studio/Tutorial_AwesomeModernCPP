---
title: "一个函数，三种报告错误的方式同时用：调用方该信哪个"
description: "同一次解析失败，返回值说没成功，输出参数和线程局部变量却给出两条不同的消息。改用 std::optional<int> 后，调用方从哪里取值，又少了哪些信息？"
chapter: 16
order: 40
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - optional
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "让 connect 返回 Connected，为什么不能直接在 Connection 上调 send？"
cpp_standard: [17, 23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一个函数，三种报告错误的方式同时用：调用方该信哪个

咱们给 `parse_int` 传一串带字母的数字，函数返回了失败。您想把原因写进日志，却发现输出参数里写了一条消息，另一个变量里也存了一条。两处写的内容还不一样，您会选哪条？

## 一段看起来很合理的错误处理

您可以在仓库里找到配套的实验目录：

```text
code/volumn_codes/ineffective-cpp/40-three-ways-to-report-error/
```

咱们在 `three/` 里同时用了返回值、输出参数和线程局部变量来报错，而 `one/` 只返回一个可能为空的结果。下面摘的是 `three/parse.h`，省去了 4 行注释：

```cpp
#pragma once
#include <cstdio>
#include <string>

inline thread_local std::string g_last_error;

inline bool parse_int(const std::string& s, int& out, std::string* err = nullptr) {
    if (s.empty()) {
        g_last_error = "empty input";
        if (err) *err = "empty input";
        return false;
    }
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            g_last_error = "non-digit at '" + std::string(1, c) + "'";
            if (err) *err = "non-digit";
            return false;
        }
        v = v * 10 + (c - '0');
    }
    out = v;
    g_last_error.clear();
    if (err) err->clear();
    return true;
}
```

咱们可以只看 `bool` 返回值来判断成功与否。要是您传了 `err`，解析失败时函数还会往这个地址写一条消息。即使省略了这个参数，函数也会更新线程里的 `g_last_error`。

咱们在 `three/callers.cpp` 里写了四处调用。前三处各选了一种判断办法，末尾则把同一次调用的返回值和两条消息一起印了出来：

```cpp
int a = 0, b = 0, c = 0;
// 调用方 1:只看返回值
if (parse_int("42", a)) std::printf("1: ok %d\n", a);
// 调用方 2:只看 err
std::string e;
parse_int("x", b, &e);
std::printf("2: err='%s' b=%d\n", e.c_str(), b);
// 调用方 3:只看全局变量
parse_int("", c);
std::printf("3: g_last_error='%s' c=%d\n", g_last_error.c_str(), c);
// 调用方 4:三个都看,可 err 和 g_last_error 消息不一样
std::string e2;
bool ok = parse_int("7y", a, &e2);
std::printf("4: ok=%d err='%s' g='%s'\n", ok, e2.c_str(), g_last_error.c_str());
```

咱们用 g++ 加上 `-O2` 编译。运行了程序以后，您能看到下面四行：

```text
1: ok 42
2: err='non-digit' b=0
3: g_last_error='empty input' c=0
4: ok=0 err='non-digit' g='non-digit at 'y''
```

编译时咱们还开了 `-Wall -Wextra`，没有收到编译器的警告。

## 输出的第 4 行里，为什么有两条不同的报错消息

请您比较第 4 行的两条消息。`err` 只说出现了非数字字符，`g_last_error` 还告诉咱们读到的是 `y`。如果日志只记了前一条，咱们回头查输入时就得自己找出那个字符。

您再看前两次失败的结果，`b` 和 `c` 的值都是 0。调用方 2 和 3 在解析前就给变量设了初值，却都忽略了返回值。咱们只看打印出来的数，分不清它是解析出来的还是初始化时写入的。

## 全局变量那一路

咱们给 `g_last_error` 加了 `thread_local`，每个线程都有自己的字符串。调用方 3 在解析空字符串后马上读了它，所以拿到了空输入的提示。

如果您在同一个线程里又调了一回 `parse_int`，原来的消息还在吗？下一回解析成功会清空它，失败则会写入新的消息。要保留这回的原因，咱们就得在下一次调用前把消息复制出来。

## 修法：一种方式

如果您只关心有没有读到整数，咱们可以让函数把解析出的整数直接交回来。您看 `one/parse.h` 里遇到非数字字符时返回了什么：

```cpp
#include <optional>
#include <string>

inline std::optional<int> parse_int(const std::string& s) {
    if (s.empty()) return std::nullopt;
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        v = v * 10 + (c - '0');
    }
    return v;
}
```

咱们现在拿到的是 `std::optional<int>`。成功时里面有解析出的整数，传入空串或遇到非数字字符时返回的是 `std::nullopt`。您可以在调用处直接判断结果里有没有值：

```cpp
if (auto v = parse_int("42")) std::printf("1: ok %d\n", *v);
if (!parse_int("x")) std::printf("2: failed\n");
```

咱们在 `if (auto v = ...)` 里检查的是 `v` 有没有值。进入了成功分支，咱们才用 `*v` 读取整数。调用方 2 也不用再准备一个可能保留旧值的 `b`。

::: warning 输入的范围
咱们上面只试了累积值能用 `int` 表示的输入。两版都没有检查整数的范围。如果您传入过长的数字串，乘法或加法的结果就可能溢出。这时程序的行为未定义，您不能指望它返回 `false` 或 `std::nullopt`。
:::

两版配套都选了 C++17。咱们在 `three/` 里用了内联变量，在 `one/` 里用了 `std::optional`。您用 g++ 复现时可以选 `-std=c++17`。

## 真要错误消息呢

可要是您还想知道哪个位置出现了非数字字符，只有空的 `optional` 就不够了。咱们可以定义一个 `ParseError`，让它记录出错的位置和原因。

如果您另用 C++23 设计接口，咱们也可以返回 `std::expected<int, ParseError>`。调用方成功时读到的是 `int`，失败时可以用 `error()` 查到对应的 `ParseError`。

要是工程用的还是 C++17，咱们可以返回 `std::variant<int, ParseError>`。您也可以自己写一个结果结构体：

```cpp
struct ParseResult { int value; ParseError error; bool ok; };
```

用这个结构体的时候，咱们得根据 `ok` 选择读取 `value` 还是 `error`。如果希望返回对象里只保留当前有效的那一项，您可以选前面的 `variant`。

## 加一种错误要改几处

要是您准备给配套补上溢出检查，两版都得在乘法和加法之前检查结果的范围。咱们在 `three/` 里发现溢出时，要写入本线程的 `g_last_error`。要是调用方还传了 `err`，也得往里面写入相应的消息，然后才能返回表示失败的 `false`。

在 `one/` 的实现里，咱们发现超出范围就可以 `return std::nullopt`。要是您选了能返回错误原因的接口，还得给 `ParseError` 增加表示溢出的取值，再从失败分支返回对应的错误值。

## -O0 也一样

咱们用 `-O0` 和 `-O2` 各编了一遍，两版程序各自的输出都没变。您换了优化选项，读取整数之前的检查还是省不得。

## 原来的写法什么时候还能用

假如调用方已经有个存放整数的变量，咱们也可以保留输出参数：

```cpp
bool try_parse(const std::string& s, int& out);
```

您拿到的返回值为真时，才去读 `out` 里的整数。要是解析失败了，咱们就跳过使用 `out` 的代码。和前面的 `err` 相比，这里的 `out` 只用来接收成功的结果。

## 参考

- [std::optional](https://en.cppreference.com/w/cpp/utility/optional)，核对如何判断有没有值，以及什么时候能解引用。
- [std::expected (C++23)](https://en.cppreference.com/w/cpp/utility/expected) 讲的是值或者错误的类型，真要错误消息的话用它。

---
title: "新增一个枚举值，为什么要改十几个地方：switch 扩散和属性表"
description: "给 Status 增加 Timeout 后，四个 switch 都没写对应的 case，程序把超时印成了 ? 500。用编译警告找漏掉的分支，再把状态属性放到同一张表里，看少填一行能不能编过。"
chapter: 16
order: 41
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - enum_class
  - array
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一个函数，三种报告错误的方式同时用：调用方该信哪个"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 新增一个枚举值，为什么要改十几个地方：switch 扩散和属性表

假如您的项目里有十几个函数分别根据状态选取属性，咱们每加一种状态就得逐个检查。下面咱们拿四个函数做实验，给请求加一个表示超时的状态。您改了状态名的打印函数，还有个要求是让程序在超时的时候重试。决定要不要重试的那段代码，会在同一个函数里吗？

## 一段看起来很合理的 switch

您可以在仓库里找到配套的实验目录：

```text
code/volumn_codes/ineffective-cpp/41-enum-value-spreads/
```

咱们把分支写在 `switch/`，把查表的版本放在 `table/`。请您找找 `switch/status.h` 里有哪些函数在读 `Status`。下面省去了 4 行注释：

```cpp
#pragma once
#include <cstdio>
#include <string>

enum class Status { Ok, NotFound, Permission, Corrupt };

inline std::string to_string(Status s) {
    switch (s) {
        case Status::Ok: return "Ok";
        case Status::NotFound: return "NotFound";
        case Status::Permission: return "Permission";
        case Status::Corrupt: return "Corrupt";
    }
    return "?";
}
inline bool is_retryable(Status s) {
    switch (s) {
        case Status::NotFound: return false;
        case Status::Permission: return false;
        case Status::Corrupt: return true;
        case Status::Ok: return false;
    }
    return false;
}
inline int http_code(Status s) {
    switch (s) {
        case Status::Ok: return 200;
        case Status::NotFound: return 404;
        case Status::Permission: return 403;
        case Status::Corrupt: return 422;
    }
    return 500;
}
inline bool log_it(Status s) {
    switch (s) {
        case Status::Ok: return false;
        case Status::NotFound:
        case Status::Permission:
        case Status::Corrupt: return true;
    }
    return true;
}
```

咱们用 g++ 的 C++17 档加 `-O2` 编译，四个状态都有对应的输出。编译时还开了 `-Wall -Wextra`，这时咱们没收到警告。

## 加一个 Timeout

现在请您复制整个 `switch/` 目录。咱们在副本的 `status.h` 里给枚举增加 `Timeout`，四个 `switch` 还保留原来的写法。您再打开副本里的 `main.cpp`，把打印循环的条件从 `i < 4` 改成 `i < 5`，程序才会印出新加的状态。下面是警告数和新增的输出：

```text
-Wswitch 警告:4 个(四个 switch 各漏一个 case)
Timeout 的输出:? 500 retry=0 log=1
```

您看 `to_string` 里的 `switch`，没有一个分支匹配新加的状态，函数就执行了后面的 `return "?"`。`http_code` 同样执行了 `return 500`。程序倒是没崩，咱们拿到的状态码却是 500，而且 `is_retryable` 返回了假。调用方照这个结果处理就不会重试了。

咱们在 GCC 的 `-Wall` 下就收到了四条 `-Wswitch` 警告。您可以试着给每个 `switch` 加上 `default: break;`，同样漏掉了 `Timeout`，这回却收不到原来的警告了。要检查有 `default` 的分支，咱们还可以打开 `-Wswitch-enum`。

要是您还在别处用 `if` 单独判断状态，`-Wswitch` 就帮不上忙了。比如下面的条件要不要加上超时，咱们得另查这段代码想处理哪些错误：

```cpp
if (s == Status::NotFound || s == Status::Corrupt) { /* 处理选中的错误 */ }
```

## 修法：属性表

要查超时的时候能不能重试，咱们刚才还得离开打印函数去找另一个 `switch`。如果把同一种状态的名字、状态码和两个开关放在一行，您就能一次看全。下面是 `table/status.h` 的写法：

```cpp
#pragma once
#include <array>
#include <cstdio>

enum class Status { Ok, NotFound, Permission, Corrupt, Count };

struct StatusInfo {
    const char* name;
    int http_code;
    bool retryable;
    bool log;
};

inline constexpr std::array<StatusInfo, static_cast<size_t>(Status::Count)> kStatus = {{
    {"Ok", 200, false, false},
    {"NotFound", 404, false, true},
    {"Permission", 403, false, true},
    {"Corrupt", 422, true, true},
}};

inline const StatusInfo& info(Status s) { return kStatus[static_cast<size_t>(s)]; }
```

咱们让枚举从零开始连续编号，表里的行也按同一顺序排列。末尾的 `Count` 给出表长，您不能把它当成有效的下标。要是您从外部读入状态值，咱们还得在查表前检查数值的范围。您拿 `Corrupt` 那一行试试，`info(s).name` 读的是名字，而 `info(s).http_code` 查的就是同一行里的状态码。

咱们把 `Timeout` 插到 `Count` 前面，再往表里添一行对应的属性：

```cpp
enum class Status { Ok, NotFound, Permission, Corrupt, Timeout, Count };
// ...
    {"Corrupt", 422, true, true},
    {"Timeout", 504, true, true},
}};
```

咱们重新编译运行，看到的是 `Timeout 504 retry=1 log=1`。您可以把它和原来的 `? 500` 对照，名字和状态码都改了，重试开关也打开了。

## 漏了表项呢

如果咱们只在枚举里加了 `Timeout` 呢？数组的大小跟着 `Count` 变成了 5，表里却只填了 4 项。您检查第 5 项的成员，会发现它的初值相当于 `{nullptr, 0, false, false}`。

::: warning 别用查表版的打印循环试漏项
咱们这里只验证初值。`table/main.cpp` 的循环会用 `%s` 打印 `s.name`。漏填末项时它的值是空指针，您不能把空指针当作字符串交给 `%s`。
:::

咱们用花括号初始化这个数组，没写出的元素也会按聚合初始化的规则得到初值。所以少填一项本身并不会引起编译错误。

要是您要求每种状态都有名字，可以在编译的时候就检查新增项。咱们把下面的断言加在数组定义之后，漏填最后一行的时候就会收到编译错误：

```cpp
static_assert(kStatus.back().name != nullptr);
```

您要检查整张表还得遍历每一行，上面的断言只检查末项。

## -O0 也一样

咱们把配套里原来的两版分别用 `-O0` 和 `-O2` 编译，每版在两档下印出的状态信息相同。

## 原来的写法什么时候还能用

把一个状态换成固定的名字或状态码，咱们查表就够了。您要是写个 `handle(s)`，收到 `Ok` 就把结果交给等待的调用方，遇到 `Corrupt` 却要重新读取损坏的数据，用 `switch` 分别调用对应的处理函数会更直接。

## 参考

- [enum class](https://en.cppreference.com/w/cpp/language/enum)，看限定作用域的枚举怎样给没有显式初值的成员编号。
- [std::array](https://en.cppreference.com/w/cpp/container/array)，对照固定长度数组和聚合初始化的写法。

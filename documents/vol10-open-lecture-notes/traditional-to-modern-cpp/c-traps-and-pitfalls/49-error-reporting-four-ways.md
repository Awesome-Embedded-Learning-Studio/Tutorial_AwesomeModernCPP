---
title: "返回码和 errno 对异常和 expected：4 个接口都报 2，输出参数还留着 99"
description: "用同一个不存在的配置文件触发 ENOENT。四处调用分别占 3、4、5、3 行，再从失败的 std::expected 取 value，捕获的异常仍带着错误码 2。"
chapter: 17
order: 49
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "给 C++ 库设计 C 接口：不透明句柄、create 配 destroy、错误走返回码"
cpp_standard: [20, 23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 返回码和 errno 对异常和 expected：4 个接口都报 2，输出参数还留着 99

这一篇是重读经典 C 系列的第四十九案，写给把 C 的配置读取函数包成 C++ 接口的您。文件都没能打开的时候，程序自然读不到里面的配置值。可要是调用处少写了一次判断，后面的代码还能拿到什么？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/49-error-reporting-four-ways/`。`run.sh` 在全新的临时目录里给两份程序传 `./missing.cfg`。咱们用 GCC 16.2.1 把 `read.c` 编成了 C17 程序，又加 `-DLIB_ONLY` 编成目标文件交给 C++23 的 `read.cpp`。这样四个入口实际走的是同一个 `fopen`。

## 失败以后，输出参数没有变

为免把格式解析的错误也算进来，咱们让 `read_config_errno` 只读第一个字节。在 Linux 上连打开文件都失败了，函数返回了 -1，失败的原因留在 `errno` 里。而 `read_config_code` 直接把失败原因作为返回值，只有成功读到了数据才往 `*out` 里写。

```c
int value = 99;
int rc = read_config_code(path, &value);
if (rc)
    printf("code=%d out=%d\n", rc, value);
```

脚本打印的是 `code=2 out=99` 和 `errno=2`。99 是咱们调用前填进去的旧值。如果您只取 `value` 不理会 `rc`，后面的代码完全有可能把 99 当成这回读到的配置。

C11 起 `errno` 是线程局部的，不同的线程各自保存错误码。可同一个线程里的后续库调用仍有可能改它。您看 `read.c` 里读取失败的分支，咱们紧接着就写了 `int saved = errno`，等保存了错误码再打印。

## C++ 调用方从哪里取回错误码

咱们在 `read_config_throw` 里调用了 C 函数 `read_config_errno`。要是它返回了负值，包装函数就把 `errno` 里的错误码放进 `std::system_error`，再把构造好的异常抛出去。您在调用处用 `catch` 捕获了异常，就能用 `e.code().value()` 拿回原来的错误码。

`read_config_expected` 则把错误码保存在了返回对象里。这里成功时的值和错误码恰好都是 `int`，所以咱们特意写出 `std::unexpected` 来区分两边：

```cpp
std::expected<int, int> read_config_expected(const char* path) {
    int v = read_config_errno(path);
    if (v < 0)
        return std::unexpected(errno);
    return v;
}
```

咱们用 C++20 档编译 `c01_old.cpp`，收到的诊断是：

```text
error: 'expected' in namespace 'std' does not name a template type
```

刚才的小文件里只有声明。咱们回到脚本按 C++23 编译的 `read.cpp`，和 C 版的目标文件链接后再运行。您看 `main` 里的 `r`，咱们在判断 `!r` 后打印了 `r.error()`。这时您已经知道读取失败了。要是还对同一个 `r` 调用 `value()` 呢？咱们把这个调用放进了另一个 `try` 里：

```text
throw=2
expected=2
value() error=2
```

咱们是在下面的 `catch` 分支里印出末行的，捕获的异常里还保留着错误码：

```cpp
catch (const std::bad_expected_access<int>& e) {
    std::printf("value() error=%d\n", e.error());
}
```

如果您本来选 `expected` 就是为了在这里不抛异常，可不能把无条件调用 `value()` 当成判断成功的替代品。

## 一张表

咱们让脚本只数源码中 `begin` 和 `end` 注释之间的行，花括号和打印都算了进去。开头的变量准备不计入行数，故意取错 `value()` 的附加实验也不算。

| 接口 | 调用代码行数 | 如果省去错误处理 |
|---|---:|---|
| 返回码和输出参数 | 3 | 本例会留下旧值 99 |
| 失败标记加 `errno` | 4 | 只看 -1 就不知道失败原因 |
| `system_error` | 5 | 本例去掉 `main` 里的捕获后无人处理异常，会调用 `std::terminate` |
| `expected` | 3 | 丢弃返回对象也就丢了错误，取 `value()` 则抛异常 |

## 这些差别提醒了什么

::: warning
2 是本机的 `ENOENT` 值，别把它当成各个平台都认的数字。脚本用具名常量核对了失败原因，您也别靠 `errno` 非零来推断一次调用失败了，得查函数的返回值。
:::

换个排版就会改变代码的行数。咱们在给旧接口做封装时更关心的是，错误能不能和它所属的调用一起传出去。如果您打算把是否改用默认配置的决定留给上层，返回一个带错误的对象，上层就不用回头找原来的 `errno` 了。

## 参考

- [cppreference：C11 的 errno](https://cppreference.cn/c/error/errno)
- [cppreference：C++23 的 expected::value](https://cppreference.cn/cpp/utility/expected/value)
- [cppreference：未捕获的异常与 terminate](https://cppreference.cn/cpp/error/terminate)

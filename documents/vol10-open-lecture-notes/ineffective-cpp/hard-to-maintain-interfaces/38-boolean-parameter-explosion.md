---
title: "给 open 的六个布尔参数再加一个必填开关，为什么得改十二处调用？"
description: "给 open 的六个布尔参数再加一个没有默认值的 create，原有十二处调用都报实参不足，逐处补上 false 才编过。换成 enum class 位掩码，旧调用还能不能原样编译？"
chapter: 16
order: 38
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - enum_class
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "从 parse_csv 到解析框架：调用方到底用到了哪些选项？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给 open 的六个布尔参数再加一个必填开关，为什么得改十二处调用？

咱们读到一行 `open`，文件名的后面紧跟着一串 `true` 和 `false`。如果您想知道调用方有没有要求截断文件，得数到第几个参数？咱们的两版示例都只设置返回对象 `File` 的 `opened` 成员，再把请求的模式印出来。请您留意下面 `f.txt` 旁边的注释，独占创建说的是调用方的意图。示例没有真的打开磁盘上的文件。

## 从调用处找出截断开关

配套代码放在了 `code/volumn_codes/ineffective-cpp/38-boolean-parameter-explosion/`。咱们把用布尔值的版本放在 `bools/`，用枚举的版本放在 `enum/`。请您对着 `bools/file.h` 的形参表看看，下面省去了文件里的 6 行注释：

```cpp
#pragma once
#include <cstdio>
#include <string>

struct File {
    bool opened = false;
};

// 参数顺序:read, write, append, truncate, binary, exclusive
inline File open(const std::string& path, bool read, bool write, bool append, bool truncate, bool binary, bool exclusive) {
    File f;
    f.opened = (read || write) && !(read && exclusive);
    std::printf("open %s: r=%d w=%d a=%d t=%d b=%d x=%d\n", path.c_str(), read, write, append, truncate, binary, exclusive);
    return f;
}
```

咱们翻到 `bools/callers.cpp`，里面是全部的十二个调用点，每个都写成了一串布尔：

```cpp
open("a.txt", true, false, false, false, false, false);      // 只读文本
open("b.txt", false, true, false, false, false, false);      // 只写文本
open("c.txt", false, true, true, false, false, false);       // 追加
open("d.bin", true, false, false, false, true, false);       // 只读二进制
open("e.txt", true, true, false, true, false, false);        // 读写截断
open("f.txt", false, true, false, true, false, true);        // 独占创建
// ... 还有六个
```

咱们给 g++ 加了 `-O2` 开启优化，编译后运行了布尔版。编译时咱们还打开了 `-Wall -Wextra`，没有收到顺序写错的警告。

## 写反两个开关，编译器能看出来吗

咱们挑出打开 `e.txt` 的那一行。文件名后面的两个 `true` 分别打开了读和写，第三个布尔值关掉了追加，第四个布尔值又打开了截断。您核对过 `truncate` 的位置，才知道注释里的读写截断和这行参数对得上。

再看打开 `f.txt` 的调用，咱们把 `truncate` 和 `binary` 两个位置的值交换一下。原来要截断的地方关掉了，二进制开关反倒开了。交换前后对应的形参类型都是 `bool`，咱们用 `-Wall -Wextra` 也没收到顺序写错的提示。

## 加一种打开模式

假如文件不存在时您希望调用方能选择要不要创建，咱们得给接口加一个 `create` 开关。原来那些调用要改吗？

咱们在 `bools/` 的形参表末尾加了 `bool create`，没给它设置默认的取值。现在函数需要的布尔值有七个，编译器在十二处调用都报了实参不足。咱们给每处补上 `false` 才编过：

```text
bools 版加 create:  签名 1 处 + 调用点 12 处 = 13 处，少一处编不过
```

咱们再试 `enum/` 的做法。文件名后面跟的是一个 `OpenMode`，每种开关占了其中的一位。您看按二进制方式读文件的调用，两个名字用按位或合成了一个值：

```cpp
open("d.bin", OpenMode::read | OpenMode::binary);
```

咱们给枚举加了 `create = 1 << 6`，原来的调用仍然只传一个模式值，原样就编过了：

```text
enum 版加 create:   枚举 1 处 + 调用点 0 处 = 1 处
```

## 把名字写到调用处

咱们回到还没加 `create` 的 `enum/file.h`。下面摘录省去了前面给过的 `File` 定义和打印十六进制模式的语句。每个开关都占了一个二进制位，您可以用 `|` 把需要的模式合起来，再用 `has` 查某一位的开关状态：

```cpp
enum class OpenMode : unsigned {
    none = 0,
    read = 1 << 0,
    write = 1 << 1,
    append = 1 << 2,
    truncate = 1 << 3,
    binary = 1 << 4,
    exclusive = 1 << 5,
};
constexpr OpenMode operator|(OpenMode a, OpenMode b) {
    return static_cast<OpenMode>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
constexpr bool has(OpenMode m, OpenMode f) {
    return (static_cast<unsigned>(m) & static_cast<unsigned>(f)) != 0;
}

inline File open(const std::string& path, OpenMode mode) {
    File f;
    f.opened = (has(mode, OpenMode::read) || has(mode, OpenMode::write)) && !(has(mode, OpenMode::read) && has(mode, OpenMode::exclusive));
    return f;
}
```

咱们从 `enum/callers.cpp` 的十二处调用里摘出前六处，您可以和上面的布尔版逐行对照：

```cpp
open("a.txt", OpenMode::read);
open("b.txt", OpenMode::write);
open("c.txt", OpenMode::append | OpenMode::write);
open("d.bin", OpenMode::read | OpenMode::binary);
open("e.txt", OpenMode::read | OpenMode::write | OpenMode::truncate);
open("f.txt", OpenMode::write | OpenMode::truncate | OpenMode::exclusive);
```

这回您找 `truncate` 就能看出谁要截断文件。咱们把 `OpenMode::read` 和 `OpenMode::binary` 对调位置，按位或得到的值不变。换成 `open("a.txt", 1)` 就编不过了，因为整数不会自动转换成这里的 `OpenMode`。

新模式 `create = 1 << 6` 占了原来没用到的一位。原来的调用没有设置它，咱们就能沿用原来的写法。要让新开关真的创建文件，您还得在实现里检查 `has(mode, OpenMode::create)`，再处理文件不存在的情况。

## 十二个调用点不是极限

如果您维护的库还有别的项目在用，加一个没有默认值的形参就得请那些项目一起改。咱们在自己的目录里还能搜到十二处调用，别的项目里该填 `true` 还是 `false`，还得问各自的调用者。

## -O0 也一样

咱们用 `-O0` 关掉优化再编译运行，两版各自打印的模式都和 `-O2` 下相同。您回头找截断开关，用布尔版的接口仍然得对着形参表数位置。

## 原来的写法什么时候还能用

咱们读 `set_visible(true)` 时，从函数名就知道打开的是什么。可要是您要同时指定读写和二进制模式，您把名字写在调用处就方便多了。标准库的 `std::ios_base::openmode` 也是位掩码类型，咱们可以写 `std::ios::in | std::ios::binary` 来组合模式。

## 参考

- [std::ios_base::openmode](https://en.cppreference.com/w/cpp/io/ios_base/openmode) 是标准库的打开模式位掩码类型，具体表示由实现选择。
- [enum class](https://en.cppreference.com/w/cpp/language/enum) 可用来核对 `open("a.txt", 1)` 中的整数为什么不能隐式转成 `OpenMode`。

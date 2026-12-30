---
title: "给 C++ 库设计 C 接口：不透明句柄、create 配 destroy、错误走返回码"
description: "C 调用方只持有不透明的 Widget 指针。前一实验的旧对象占 8 字节，这个实现的对象占 28 字节。widget_get 成功返回 0，空句柄返回 -1，索引越界返回 -2，调用方须提供有效的输出地址。"
chapter: 17
order: 34
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "库的 Widget 加了一个 int，旧调用方越界写入：ABI 兼容看什么"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给 C++ 库设计 C 接口：不透明句柄、create 配 destroy、错误走返回码

这一篇是重读经典 C 系列的第三十四案。前一案里咱们[给库里的 Widget 加了一个成员](33-abi-layout-change.md)。旧调用方只给 `Widget` 留了 8 字节，换了库以后，构造函数就写出了对象的范围。要是咱们改成由库自己分配对象，调用方还得知道它有多大吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/34-c-api-design/`，`widget_c.h` 是给调用方用的 C 接口，`widget_impl.cpp` 是背后的 C++ 实现，`caller_c.c` 是咱们扮演的 C 调用方。咱们用 `run.sh` 把实现和调用方各编成 `.o`，看的是符号、看的是 `sizeof` 藏在哪，链接也跑了一遍。环境用的是 GCC 16.2.1。

## C 接口

咱们从 `widget_c.h` 里摘出声明，省去了头文件防重复包含的部分和说明性注释：

```c
#ifdef __cplusplus
extern "C" {
#endif

typedef struct Widget Widget;     /* 不完整类型，调用方不知道 sizeof */

Widget* widget_create(int a, int b);
void widget_destroy(Widget* w);
int  widget_a(const Widget* w);
int  widget_get(const Widget* w, int key, int* out);

#ifdef __cplusplus
}
#endif
```

`typedef struct Widget Widget` 给尚未定义的结构体起了个别名。咱们可以声明指向它的指针，却没法在这里求对象的大小。您再看函数签名，`widget_create` 收的是两个整数，返回的指针就是句柄。其余三个函数才把句柄放在第一个参数的位置，两个只读操作用的是 `const Widget*`。

## C++ 实现

下面咱们摘出 `widget_impl.cpp` 的对象定义和创建、销毁、按下标取值的代码。注释里的版本号用来说明成员是怎么加进来的。`tag` 沿用了前一案里加标记的做法，`extra` 是这回咱们另外加的数组。配套目录里只提供了一个实现，您不用再去找其他版本。单独读取 `a` 的函数留到后面讲：

```cpp
#include "widget_c.h"
#include <new>

struct Widget {
    int tag = 0x1234;      // v2 加的
    int a;
    int b;
    int extra[4] = {};     // v3 加的
};

extern "C" {

Widget* widget_create(int a, int b) {
    return new (std::nothrow) Widget{0x1234, a, b};
}

void widget_destroy(Widget* w) {
    delete w;              // delete NULL 是 no-op
}

int widget_get(const Widget* w, int key, int* out) {
    if (!w) return -1;
    if (key < 0 || key >= 4) return -2;
    *out = w->extra[key];
    return 0;
}

}
```

咱们把 `Widget` 的完整定义留在了实现里，`tag` 和 `extra` 的定义都不用放进公共头文件。四个函数的定义都有 C 语言链接。

## 调用方用到的是哪些符号

下面咱们只摘 `nm` 里跟接口有关的名字，省去了调用方引用的运行库符号和实现一侧的地址列，分组标题也做了简写。

```text
=== C 调用方找的符号 ===
                 U widget_a
                 U widget_create
                 U widget_destroy
                 U widget_get

=== 实现导出的符号 ===
T widget_a
T widget_create
T widget_destroy
T widget_get
```

咱们能对上的，是四个没有修饰的接口名字。光看 `nm` 可读不出对象的大小。脚本另外编译了一个能看到完整定义的小程序，量到的 `sizeof(Widget)` 是 28 字节，里面放的是 `tag`、`a`、`b` 和 `extra[4]`。

前一案的 `Widget w(10, 20)` 在栈上留了 8 字节给对象。现在咱们写的是 `Widget* w = widget_create(10, 20)`，本机指针的大小也是 8 字节。您可以沿用脚本里编译 `caller_c.c` 的选项，把原来的 `-c` 换成 `-S`，再用 `-o -` 代替原来的输出选项。咱们在 `widget_create` 返回后看到了 `movq %rax, %rbx`，编译器把指针存在了寄存器里。对象本身由库里的 `new` 分配。

您看，前一案旧类的大小是 8 字节，而这次量到的是 28 字节。咱们比较的是两种接口设计，没有在同一套 C 接口下做两个版本的链接对照。只要句柄的用法和函数的二进制接口保持兼容，单改库里的私有布局就不要求调用方重编。

## 对象的生和死

```text
create  成功时返回指向新对象的句柄，本例分配失败返回 NULL
destroy 接一个句柄，delete，NULL 安全
```

咱们从哪个库拿到了句柄，就调那个库的 `destroy` 把它还回去。您要是在 Windows 上跨动态库（DLL）传指针，两边用的内存分配器可能都不一样。让库里负责 `new` 的代码配上相应的 `delete`，调用方就不用猜能不能拿 `free` 释放了。

本例里咱们可以直接传空指针给 `widget_destroy`，因为它用的是允许空指针的 `delete`。您换一个库就得看它的说明，不能从函数的名字猜它是否接受空句柄。

## 错误怎么传

```c
int rc = widget_get(w, 99, &v);
```

咱们把 `widget_get` 的返回码存在 `rc` 里。成功的返回值是 0，句柄 `w` 为空时返回的是 -1，索引越界时返回的是 -2。这里的 `out` 是另一个指针，函数没有检查它的有效性。您得像调用方那样传入可写的 `&v`，否则走到 `*out` 的赋值就有问题了。

配套的 C 程序把 `rc` 打印了出来。您自己调用时可以用 `if (rc != 0)` 判断是否失败。只要走了上面的错误分支，原来的 `v` 就不会被改写。之前的值即使还在，您也不能把它当成这次调用的结果。

前面略去的 `widget_a` 直接返回 `w ? w->a : 0`。您要是给了空句柄，得到的也是零，跟成员的值恰好为零分不清。所以咱们在创建后就得检查句柄。

## 一张表

```text
              直接导出 C++ 类(前一案)     C 接口(这一案)
调用方知道    对象的完整定义             句柄和函数声明
加成员        布局改变要重编             私有布局不暴露，接口保持兼容即可
创建          调用方定义局部对象         库的 create
释放          离开作用域自动销毁         调用方调库的 destroy
错误          没有演示错误接口           get 返回状态码
C 能调        不能直接使用类声明         能通过公共头文件调用
```

## 这些差别提醒了什么

咱们还可以拿 SQLite 的数据库连接做个对照，调用方手里拿的也是不透明的 `sqlite3*`。这样调用方就不用依赖对象的内部布局了。可您要是改了函数签名或者句柄的含义，老程序照样可能没法正常工作了。

要是您的库得让 C 程序调用，可以把 C++ 的实现留在库里，用 C 能理解的函数签名公开操作。如果以后的实现会抛异常，咱们还得在 C++ 一侧处理好它，再按接口的约定向调用方报告错误。

## 参考

- [库的 Widget 加了一个 int，旧调用方越界写入：ABI 兼容看什么](33-abi-layout-change.md) 里可以对照调用方和库各自用的对象大小。
- [Lua 的 C 接口](https://www.lua.org/manual/5.4/manual.html#4) 里能找到 `lua_State*`、`lua_newstate` 和 `lua_close`。咱们在这里借鉴的是句柄管理，Lua 的错误处理另有约定。

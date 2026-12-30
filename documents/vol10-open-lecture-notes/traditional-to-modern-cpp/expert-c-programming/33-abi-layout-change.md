---
title: "库的 Widget 加了一个 int，旧调用方越界写入：ABI 兼容看什么"
description: "库 v1 的 Widget 有两个 int，v2 多了一个 int tag_。旧调用方按 v1 的布局预留 8 字节，v2 构造函数写入 12 字节。本次链接成功，运行时却报 stack smashing detected，退出码为 134。"
chapter: 17
order: 33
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
  - "同样的成员换个顺序，sizeof 从 12 变 8：结构体布局、对象表示和对齐"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 库的 Widget 加了一个 int，旧调用方越界写入：ABI 兼容看什么

这一篇是重读经典 C 系列的第三十三案。您给库里的类加了一个私有成员，公开的函数一个都没改，原来的调用方还能接着用吗？咱们用同一个目标文件分别链接新旧两个版本的库。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/33-abi-layout-change/`，`v1/` 和 `v2/` 是同一个库的两个版本，调用方写在了 `caller_old.cpp`。咱们用 `run.sh` 把调用方按 v1 头文件编一次，分别链了 v1 库和 v2 库，把两边的结果都看一遍。咱们在 x86_64 上用的是 GCC 16.2.1。

## 两个版本的 Widget

咱们看 `v1/widget.h`：

```cpp
class Widget {
public:
    Widget(int a, int b);
    int a() const;
    int b() const;
    int sum() const;
private:
    int a_;
    int b_;
};
```

您再看 `v2/widget.h`，跟上一版只差了一处，`a_` 前面插了一个 `tag_`：

```cpp
private:
    int tag_;     // 新加,放在最前面
    int a_;
    int b_;
```

咱们看到的公开接口（函数名、参数、返回类型）一字没变。`v2/widget.cpp` 的构造函数多初始化一个 `tag_(0x1234)`。

## 符号名一字不差

咱们用 `nm -C` 把函数名还原。您看每行开头的 `T`，它表示这个符号定义在目标文件的代码段里。两版都能看到两行同名的构造函数，分别对应完整对象和基类子对象的构造入口。下面合并了同名行，去掉了地址列，分组标题也做了简写。

```text
=== v1 ===
T Widget::Widget(int, int)
T Widget::a() const
T Widget::b() const
T Widget::sum() const

=== v2 ===
T Widget::Widget(int, int)
T Widget::a() const
T Widget::b() const
T Widget::sum() const
```

您看，链接器要找的函数在两边都有定义。这里的修饰名包含了类名、函数名和参数类型等信息，却没包含成员的布局，所以这次改动没让链接器报错。

## 调用方按 v1 头编，链 v2 库

咱们把调用方的源文件摘出一段，省去了打印函数的头文件，注释里标的是旧布局的大小：

```cpp
#include "widget.h"         // v1 的头
int main() {
    std::printf("sizeof(Widget)=%zu\n", sizeof(Widget));   // 8
    Widget w(10, 20);        // 在栈上留 8 字节
    std::printf("a=%d b=%d sum=%d\n", w.a(), w.b(), w.sum());
}
```

咱们按 v1 头编，得到的 `sizeof(Widget)` 是 8，`Widget w(10, 20)` 在栈上给 `w` 留了 8 字节。链 v1 库就没问题了，输出的是 `a=10 b=20 sum=30`。

咱们改链 v2 库。下面只摘运行库的报错和脚本记录的退出码，省去了随运行环境变化的 shell 提示：

```text
*** stack smashing detected ***: terminated
exit=134
```

咱们看 v2 的 `Widget::Widget`，写 `tag_` 用了 4 字节，写 `a_` 又用了 4 字节，算上 `b_` 的 4 字节，总共写了 12 字节。可原来的 `w` 只有 8 字节，最后写 `b_` 的 4 字节已经越界了。您把旧调用方和新构造函数各编成汇编，就能看到构造函数最后写入的位置，正好是旧调用方存放栈保护值（canary）的地方。

链接器找到了调用方要的函数，程序也就跑起来了。咱们看到的报错来自运行时的栈保护检查。要是换了编译环境，您未必能看到同样的提示。

咱们让调用方按 v2 头编、链 v2 库，双方对大小的认识都是 `sizeof(Widget)=12`，程序这次正常结束了。您要是让调用方自己给对象留空间，两边就得对它的大小、对齐和成员偏移有一致的认识。

## ABI 看什么

咱们说的 ABI（Application Binary Interface，应用二进制接口）约定了已经编好的代码怎么互相调用和访问数据。您在给库换版本的时候，可以按下面的项目检查：

```text
项目              需要核对的变化
sizeof            对象大小改变，旧调用方预留的空间可能不够
成员偏移          读写同一字段时双方使用的偏移是否一致
虚表布局          旧调用方或旧派生类使用的槽位还能否对应
函数签名          参数或返回类型改变，旧调用方可能传错数据
导出符号          删除仍被引用的符号会破坏兼容，新增独立符号通常不影响旧调用方
调用约定          参数、返回值或栈清理由谁负责，双方约定须一致
inline 函数体     旧调用方可能仍含旧逻辑，需检查与新版能否混用
模板              调用方已有的实例化结果能否和新库一起使用
```

咱们在这里加了成员，`sizeof` 和成员偏移一起变了。即使原来的导出符号还在，原来的调用方也没法照旧用这个类。

## 怎么不破坏 ABI

- **把实现放到类外**。咱们可以让 `Widget` 只保存一个指向 `Impl` 的指针，这种做法叫 Pimpl。只改 `Impl` 的私有数据，公开的 `Widget` 就不必跟着改变大小。
- **保留旧入口**。在不改对象布局和已有接口的前提下，增加独立的非虚成员函数通常不影响原有调用方。
- **检查派生类**。即使把虚函数加在末尾，旧的派生类也可能没给新槽位留空间。咱们不能只看基类原有槽位有没有挪动。
- **核对工具链**。哪怕都用 GCC，标准库的 ABI 选项不同也可能影响 `std::string` 等类型。您要是跨库传这些对象，还得核对双方用的库和编译选项。

咱们直接链接了目标文件，用的还不是动态库。旧目标文件跟新库混用的时候，静态链接也会遇到同样的问题。

## 一张表

```text
                  v1 库 + v1 头    v2 库 + v1 头     v2 库 + v2 头
sizeof(Widget)    8               8(调用方以为)      12
构造函数写        8 字节          12 字节            12 字节
结果              对              stack smashing     对
链接              过              过(符号名一样)      过
```

## 这些差别提醒了什么

您要是遇到本例这样的布局变更，得让所有依赖旧布局的代码按新头文件重编，然后链接重编的结果。要是只拿旧的目标文件重新链接，里面预留的空间可不会自动变大。

咱们发新库时得告诉调用方哪些接口还能直接用。要是必须支持原来的二进制程序，咱们还可以保留原来的类型和入口，给新的布局另开接口。

## 参考

- [Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html) 讲的是 Linux 上 GCC 和 clang 用的 C++ ABI，对象布局、虚表、修饰名都在里面。
- [GCC 标准库的双 ABI](https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_dual_abi.html) 解释了为什么同一套工具链也要注意库的选择。

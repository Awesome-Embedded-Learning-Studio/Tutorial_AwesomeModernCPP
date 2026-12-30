---
title: "只链接对手动遍历：1 个初始化入口构造 2 个对象，析构按相反顺序执行"
description: "在 Linux x86-64 自定义入口上遍历 .init_array，给 atexit 与 __cxa_atexit 共用一份登记表。两份程序都带 8 字节的初始化数组，只有遍历数组的版本构造了两个全局对象，并在退出时按相反顺序析构它们。"
chapter: 17
order: 59
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "默认启动对自定义入口：写出 6 字节，静态最小版只做 2 次系统调用"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 只链接对手动遍历：1 个初始化入口构造 2 个对象，析构按相反顺序执行

这一篇是重读经典 C 系列的第五十九案，写给已经写好程序入口、想让全局对象也能正常开始和结束生命期的您。咱们写过一个[用系统调用写字和退出的自定义入口](57-custom-entry-minimal.md)。咱们给它加上调用初始化函数和登记退出回调的能力，看看两个对象的构造和析构能不能都跑起来。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/59-global-ctors-dtors-minimal/`。`start.c` 用的是 C17，而 `objects.cpp` 用的是 C++17。咱们在 Linux x86-64 上用 GCC 16.2.1 编译。您在 `run.sh` 里能找到 `-ffreestanding -O0`，链接时咱们还指定了下面的选项：

```text
-nostdlib -static -no-pie -Wl,-e,my_entry
```

咱们没有链接上一案依赖 libc 和异常支持的分配器。

## 把两个对象链进来，输出没变

咱们让 `emit` 用 `write` 系统调用写一个字符。入口打印的是 `>`，代表程序主体的那句代码打印 `M`，通过 `atexit` 登记的普通回调打印 `E`。程序里没有名为 `main` 的函数，所以这个 `M` 只是一个位置标记。纯 C 版给了 `>ME`。

咱们在 C++ 文件里只放了一对对象，构造时写的是大写字母，析构时写对应的小写字母：

```cpp
struct Label {
    char end;
    Label(char begin, char finish) : end(finish) { emit(begin); }
    ~Label() { emit(end); }
};
Label first('A', 'a');
Label second('B', 'b');
```

咱们把对象链进来时给 C 入口定义了 `SKIP_INIT`，程序的输出仍然是 `>ME`。可 `readelf -SW` 已经列出了 `.init_array`，大小一栏写的是 `000008`。在本机它只装了一个函数指针。咱们调用这个指针指向的初始化函数，它会按定义的顺序构造 `first` 和 `second`。如果您跳过了这个调用，连析构回调的登记也会一起跳过。

## 谁把小写字母登记进去

咱们去掉 `SKIP_INIT` 再跑一回。请您在 `my_entry` 写出 `>` 的地方停一下，接下来就是遍历初始化表的循环。链接器给出了起止地址，末端符号指的是数组尾后的位置。这里的 `Callback` 是指向无参数、无返回值函数的指针：

```c
for (Callback* p = __init_array_start; p != __init_array_end; ++p)
    (*p)();
```

构造函数写的都是大写字母，源码里没有手写 `first` 或 `second` 的析构调用。那小写字母从哪来？脚本给 G++ 加了 `-fuse-cxa-atexit`。咱们运行 `nm -u objects.o`，查到的是目标文件需要外部提供的符号：

```text
U __cxa_atexit
U __dso_handle
U emit
```

`__cxa_atexit` 收到析构入口、对象地址和所属模块的标识。咱们只有一个静态链接的程序，所以保存前两项，没有做按模块分组的处理。普通 `atexit` 收的是不带参数的函数，`start.c` 另留了 `plain` 成员给它，这样就用不着在不同类型的函数指针之间做强制转换了。

咱们把两类回调存在同一张退出回调登记表里。等两个对象都初始化完了，咱们才登记写 `E` 的函数。退出时咱们从登记表的末尾逐项取回调，取出一项就把登记的数量减一，再根据存的是哪种函数指针决定是否传对象地址。所以 `E` 出现在 `b` 前面，而 `a` 排在了末尾。

## 一张表

| 程序 | `.init_array` | 实际输出 | `size` 的 `dec` 列 |
|---|---|---|---:|
| `plain`，只链 C 入口 | 没有列出 | `>ME` | 935 |
| `skipped`，链接对象但跳过遍历 | 8 字节 | `>ME` | 1212 |
| `full`，调用初始化函数并执行回调 | 8 字节 | `>ABMEba` | 1250 |

## 这些差别提醒了什么

::: warning
咱们的登记表只容得下 4 项，满了就返回失败。本例用了两个析构回调和一个普通回调，咱们没验证注册失败后的恢复，也没实现共享库卸载时按模块清理的 `__cxa_finalize`。
:::

`nm -u full` 的输出为空，只能说明眼前用到的符号都找到了。咱们用 `-fno-exceptions` 关闭了异常，又用 `-fno-rtti` 关闭了运行时类型识别。程序没有接入异常展开或依赖 RTTI 的动态类型查询。入口也没给 `thread_local` 准备线程存储和线程退出时的析构登记，更没提供[函数内静态对象的并发初始化支持](55-function-static-init-runtime.md)。

如果您想继续给这个程序加特性，可以单独编出包含新特性的目标文件，用 `nm -u` 看它向运行库要了什么，再从入口检查执行时究竟有没有调用相应的函数。您还可以在配套目录的副本里改一下脚本，在 `nm -u full` 的前面添一行 `nm -u skipped`。这样咱们就能在临时目录清理之前查完两个程序。两条命令的输出都是空的，可您对照表里的字母就知道，只有 `full` 执行了两个对象的构造和析构。

## 参考

- [Itanium C++ ABI：对象构造和析构登记](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#dso-dtor)
- [cppreference：C++ 非局部变量的初始化](https://cppreference.cn/cpp/language/initialization)
- [cppreference：存储期与线程局部变量](https://cppreference.cn/cpp/language/storage_duration)

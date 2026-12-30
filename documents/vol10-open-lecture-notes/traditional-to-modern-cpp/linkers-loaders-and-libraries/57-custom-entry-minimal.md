---
title: "默认启动对自定义入口：写出 6 字节，静态最小版只做 2 次系统调用"
description: "给 Linux x86-64 写一个 my_entry。包含 execve 时，strace 在动态版记下 32 次调用，在静态最小版记下 3 次。size 的 dec 列分别为 548 和 205。"
chapter: 17
order: 57
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "默认入口对自定义入口：初始化表还有 16 字节，2 个全局对象却没构造"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 默认启动对自定义入口：写出 6 字节，静态最小版只做 2 次系统调用

这一篇是重读经典 C 系列的第五十七案，写给读过 `_start` 之后想自己写程序入口的您。咱们让程序写出 `entry` 和换行就结束进程。没有 `main` 了，程序运行还要谁帮忙？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/57-custom-entry-minimal/`。`run.sh` 只面向 Linux x86-64 的 64 位系统调用接口。咱们用的编译器是 GCC 16.2.1。咱们把 `entry.c` 按 C17 编成了动态版和静态版，又按 C++17 编了一个静态版，另有带 `main` 的 `normal.c` 做对照。脚本用 GNU `size` 量出了各节区的大小，系统调用的记录则由 `strace` 7.4 从 `execve` 开始采集。

## 让链接器从 my_entry 开始

咱们在 `normal.c` 的 `main` 里调用了库函数 `write`。下面摘的是调用表达式：

```c
write(1, "entry\n", 6)
```

常规版根据写出的长度返回状态。自定义版连 `write` 的库函数都不调，咱们用 GCC 内联汇编直接执行 `syscall`。下面摘的是 `run.sh` 里的两条编译命令，`DIR` 指向配套源码所在的目录。要是您想单独试一回，可以在配套目录的 Bash 终端里执行 `DIR=$PWD`，再换到空的临时目录里运行下面的命令。您从两条命令共用的 `flags` 里找找，咱们给链接器指定的入口叫什么？

```bash
flags=(-O0 -no-pie -nostartfiles -fno-stack-protector -Wl,-e,my_entry)
gcc -std=c17 "${flags[@]}" "$DIR/entry.c" -Wl,--no-as-needed -lc -o dynamic
gcc -std=c17 "${flags[@]}" -static "$DIR/entry.c" -o minimal
```

咱们用 `-nostartfiles` 去掉了标准启动文件，再用 `-Wl,-e,my_entry` 把入口名交给了链接器。C++ 版给入口加了 `extern "C"`，所以入口的名字也叫 `my_entry`。

要是您在入口里写了 `return`，谁来接返回值呢？进程入口没有等在外面的普通调用者，所以咱们标了 `noreturn`，实际结束程序靠的是退出系统调用。您还能在声明里找到另一个属性，写的是 `force_align_arg_pointer`。它让 GCC 生成的入口代码能调整栈对齐。

咱们来看写出消息的那段汇编。`"=a"` 指定了接收返回值的寄存器，而 `"0"` 让调用号和这个输出共用寄存器。本机的 `D`、`S`、`d` 分别把文件描述符、缓冲区地址和长度交给 `rdi`、`rsi`、`rdx`。

```c
__asm__ volatile("syscall"
                 : "=a"(written)
                 : "0"(1L), "D"(1L), "S"(msg), "d"(6L)
                 : "rcx", "r11", "memory", "cc");
```

本机 `write` 的调用号为 1，而 `exit` 的调用号为 60。退出时咱们还要查 `written` 是否等于 6，如果写出的字节不够就以非零状态结束，咱们没有实现重试。

## 入口里只有两处 syscall，为什么数出更多

咱们取出静态 C 版 `minimal` 的跟踪记录，扣掉启动它的 `execve`，剩下的两行是：

```text
write(1, "entry\n", 6)                  = 6
exit(0)                                 = ?
```

咱们在动态版里刻意用 `--no-as-needed -lc` 保留了对 libc 的依赖。`readelf -l` 列出了 `INTERP`，也就是 ELF 指定的解释器。动态装载器还得把依赖的库映射进进程，这回 `strace` 数到了 8 次 `mmap` 和 2 次 `openat`。这些数包含进入 `my_entry` 之前的工作，不能只数源码里的 `syscall`。

## 一张表

| 本机产物 | `size` 的 text / data / bss | `dec` 合计 | 含 `execve` 的系统调用次数 |
|---|---|---:|---:|
| 动态 C 入口 | 316 / 232 / 0 | 548 | 32 |
| 静态 C 入口 | 205 / 0 / 0 | 205 | 3 |
| 静态 C++ 入口 | 202 / 0 / 0 | 202 | 3 |
| 静态 C，常规 `main` | 719208 / 22744 / 22784 | 764736 | 17 |

`dec` 是 `text`、`data` 和 `bss` 三项相加的字节数，您不能拿它当磁盘上的 ELF 文件长度。常规版和最小版都加了 `-static`，可常规版还链接了启动和库函数所需的代码。如果您换了工具链或装载环境，量出的大小和调用次数都可能变。

## 这些差别提醒了什么

::: warning
即使 `nm -u minimal` 没列出未定义的符号，咱们仍得靠 Linux 装载 ELF、准备进程地址空间和初始栈。程序用到的系统调用接口也由 Linux 提供。您要看到程序写出的文字，还得确保文件描述符 1 指向的目标可以写入。
:::

您若把全局对象加进来，光有这样的入口还不够。咱们已经看到了[自定义入口跳过初始化表的后果](54-global-ctors-before-main.md)。要是您构造对象还得申请存储，分配失败的消息该怎么传给调用方？下一案咱们借用常规启动环境单独试一回，再回到这里的入口，[补上全局对象的构造和析构](59-global-ctors-dtors-minimal.md)。

## 参考

- [Linux 手册：syscall 的各架构参数传递方式](https://man7.org/linux/man-pages/man2/syscall.2.html)
- [GNU ld：指定入口和保留依赖](https://sourceware.org/binutils/docs/ld/Options.html)
- [glibc：x86-64 程序入口处的栈](https://codebrowser.dev/glibc/glibc/sysdeps/x86_64/start.S.html)

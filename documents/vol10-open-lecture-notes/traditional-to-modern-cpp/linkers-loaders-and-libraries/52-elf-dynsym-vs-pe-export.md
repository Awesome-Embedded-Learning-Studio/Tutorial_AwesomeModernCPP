---
title: "ELF 动态符号对 PE 导入导出：2 个函数藏起 1 个，加法仍得 12"
description: "跟着 add 核对 .dynsym、.dynstr 和调用方的 UND。把默认可见性改为 hidden 后，detail 从动态符号表消失，在普通符号表里从 T 变成 t。Windows 的 PE 检查方法本机未实测。"
chapter: 17
order: 52
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "Linux 共享库对 Windows DLL：同一个加法，Linux 用 3 个库名找到 1 份实现"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# ELF 动态符号对 PE 导入导出：2 个函数藏起 1 个，加法仍得 12

这一篇是重读经典 C 系列的第五十二案，写给用 `nm` 在库里找到了函数、换个程序却找不到它的您。咱们沿用[共享库里的加法接口](51-so-and-dll.md)，让 `add` 把计算交给了另一个函数 `detail`，对外只打算公开原来的加法接口。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/52-elf-dynsym-vs-pe-export/`。咱们运行 `./run.sh`，把 `add.cpp` 按 C++17 编成了两版共享库。头一回用的是 `-fvisibility=default`，第二回换成了 `-fvisibility=hidden`。两回都让 C17 的 `caller.c` 调用。咱们在 x86-64 Linux 上做的实验，用的编译器是 GCC 16.2.1，查符号用的是 GNU binutils 2.47。

## 从函数名找到定义

`add` 声明里的宏 `API` 控制函数的可见性。咱们把它在 Linux 下展开，得到的就是下方返回类型前面的 `__attribute__` 标注。两个函数用的都是 C 语言链接，只有 `add` 明说了自己要保留默认可见性：

```cpp
extern "C" int detail(int a, int b) { return a + b; }
extern "C" __attribute__((visibility("default")))
int add(int a, int b) { return detail(a, b); }
```

您用 `readelf -SW` 查库里的节区，其中的 `.dynsym` 是动态符号表，而 `.dynstr` 是字符串表。符号表里记的是偏移，您要读名字还得按偏移到字符串表里找。`readelf -W --dyn-syms` 已经替咱们查好了名字。您可以在下面两组记录里各找一回 `add`。头两行摘自默认构建的动态符号表，后两行是咱们用 `readelf -p .dynstr` 查到的字符串：

```text
5: 000000000000111d    31 FUNC    GLOBAL DEFAULT   11 add
6: 0000000000001109    20 FUNC    GLOBAL DEFAULT   11 detail
[    55]  detail
[    5c]  add
```

`5:` 是符号表里的序号，`5c` 是字符串表里的十六进制偏移。您要是把序号当偏移去找就找错位置了。咱们再换用 `objdump -T` 查一回，`add` 和 `detail` 的定义都在 `.text`。

## 库里还在用的函数，怎么就查不到了

咱们改用 `hidden` 后再查原来的两个函数，`readelf` 只列出了 `add`。下面的首行和末行分别摘自库和调用方的动态符号表，中间是普通 `nm` 查到的辅助函数：

```text
5: 00000000000010fd    31 FUNC    GLOBAL DEFAULT    9 add
00000000000010e9 t detail
4: 0000000000000000     0 FUNC    GLOBAL DEFAULT  UND add
```

小写 `t` 告诉咱们，未剥离符号的库里还留着 `detail` 的本地代码符号。调用方那行的 `UND` 表示它引用了 `add`，函数的定义要从别处找。咱们运行两份程序，得到的都是 `add(7,5)=12`，因为库里调用自己的 `detail` 并不需要把它作为对外接口导出。

## Windows 的两端各查一遍

**下面的 Windows 命令在本机未实测。** 沿用上一案的 MSVC x64 命令，用本案的 `add.cpp` 走 `dllexport` 那一路。Windows 的可执行文件和 DLL 用 PE 格式，您可以分别执行：

```bat
dumpbin /exports calc.dll
dumpbin /imports caller.exe
```

您可以在 DLL 的导出名单里查 `add`，再到调用程序的导入名单里核对 `calc.dll` 名下有没有它。对于按名字导入的普通函数，装载器会把根据导入信息找到的函数地址填进导入地址表，调用程序才有了可用的地址。函数的导出也可以用序号，不过本例的接口按名字查。

## 一张表

| 要找的对象 | ELF 默认构建 | ELF 隐藏构建 | PE 上的检查方法，未实测 |
|---|---|---|---|
| 库对外的 `add` | 有定义 | 有定义 | 查 DLL 的 `/exports` |
| 库内的 `detail` | 动态符号表里有，`nm` 为 `T` | 动态符号表里没有，`nm` 为 `t` | 核对它有没有误列进导出名单 |
| 程序所需的 `add` | `UND` | `UND` | 查程序的 `/imports` |

## 这些差别提醒了什么

::: warning
普通 `nm` 能看到的符号不一定能从动态库外面引用。而程序里的 `add` 显示为 `UND` 也不表示程序链接失败了，您得连同它依赖的库一起查。
:::

您可以把两版 `objdump -T` 的输出并排放，只比较自己定义的函数名。咱们要查的是 `detail` 这样的内部函数有没有意外公开。要是函数的名字没动，参数指向的对象却变大了呢？咱们保留原来的程序，试试[只换共享库时对象大小不一致的后果](53-replace-shared-lib.md)。

## 参考

- [Microsoft Learn：PE 格式中的导出目录、导入目录与导入地址表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)
- [第五十案：符号名、重载和 extern C](50-objects-and-symbols.md)

---
title: "Linux 共享库对 Windows DLL：同一个加法，Linux 用 3 个库名找到 1 份实现"
description: "把 C++ 的 add 做成共享库，C 调用方传入 7 和 5 得到 12。用 readelf 和 ldd 核对链接名、SONAME 和实际文件，另附 Windows 的两种导出方法，本机未实测。"
chapter: 17
order: 51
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
  - "目标文件里多出来的那些字母:符号名、重载和 extern C"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# Linux 共享库对 Windows DLL：同一个加法，Linux 用 3 个库名找到 1 份实现

这一篇是重读经典 C 系列的第五十一案，写给分不清目录里几个名字相近的 `.so` 文件各有什么用的您。咱们在[符号名和语言链接](50-objects-and-symbols.md)里看过 `extern "C"` 的作用。这回咱们把 C++ 写的加法函数放进共享库，让 C 程序在启动时找到它依赖的库。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/51-so-and-dll/`。咱们把 `add.cpp` 按 C++17 编成了库，而 `caller.c` 按 C17 编成了调用程序。您在 x86-64 Linux 上运行 `./run.sh` 时，可以对照咱们用的工具版本。咱们用 GCC 16.2.1 编译，用的链接器是 GNU ld 2.47，运行库是本机的 glibc 2.44。`add.def` 留给 Windows 的第二种构建方法。

## 链接时写的是 calc，运行时找的是谁

咱们在库里只写了一个加法函数：

```cpp
extern "C" API int add(int a, int b) {
    return a + b;
}
```

本机编译时 `API` 展开成了空串，而 `extern "C"` 让 C 调用方能用 `add` 这个名字。咱们把脚本在临时目录里执行的命令列在下面，`DIR` 指向配套源码所在的目录。请您留意末行的单引号，有了它们，Shell 就把 `$ORIGIN` 原样交给了链接器，等装载器来展开程序所在的目录：

```bash
g++ -std=c++17 -fPIC -shared -Wl,-soname,libcalc.so.1 "$DIR/add.cpp" -o libcalc.so.1.0
ln -s libcalc.so.1.0 libcalc.so.1
ln -s libcalc.so.1 libcalc.so
gcc -std=c17 "$DIR/caller.c" -L. -lcalc -Wl,-rpath,'$ORIGIN' -o caller
```

`-fPIC` 让编译器生成位置无关的代码，而 `-shared` 让链接器产出共享库。您回到开头用 `g++` 编库的那一行，把 `-o` 后面的名字和 `-soname` 后面的名字对着看。前者是输出文件的名字，后者是调用方记录库依赖时用的名字。咱们用 `readelf -d` 分别查看库和调用方，略去左边的数值列，摘出和查找有关的三项：

```text
(SONAME)             Library soname: [libcalc.so.1]
(NEEDED)             Shared library: [libcalc.so.1]
(RUNPATH)            Library runpath: [$ORIGIN]
```

`-lcalc` 让链接器在这里找到了 `libcalc.so`。您再看 `NEEDED` 那一行，`caller` 记下的却是 `libcalc.so.1`。咱们在脚本的临时目录里跑 `ldd ./caller`，找到的正是同目录下的 `libcalc.so.1`。您沿着符号链接再走一步，就能找到以 `.1.0` 结尾的文件。程序给出的结果是 `add(7,5)=12`。

## 换到 Windows，导出名字写在哪里

**下面的 Windows 命令在本机未实测。** 如果您用的是 MSVC 的 x64 开发者命令提示符，可以在配套目录的副本里试下面的命令。`_WIN32` 生效的时候，`API` 展开后的写法是 `__declspec(dllexport)`，而 C 调用方在声明上写了 `__declspec(dllimport)`。

```bat
cl /nologo /std:c++17 /LD add.cpp /link /OUT:calc.dll /IMPLIB:calc.lib
cl /nologo /std:c17 caller.c calc.lib /Fe:caller.exe
dumpbin /exports calc.dll
caller.exe
```

如果您维护的是一份单独的导出名单，可以用下面的命令替换第一行。`USE_DEF` 让代码里的导出标记展开为空串，`/DEF` 指向配套的模块定义文件，里面的 `EXPORTS` 列出了 `add`。

```bat
cl /nologo /std:c++17 /DUSE_DEF /LD add.cpp /link /DEF:add.def /OUT:calc.dll /IMPLIB:calc.lib
```

## 一张表

| 您在查什么 | Linux 本机记录 | MSVC 上可检查的位置，未实测 |
|---|---|---|
| 调用方链接时用谁 | `-lcalc` 找到 `libcalc.so` | 链接命令里的导入库 `calc.lib` |
| 运行时依赖谁 | `NEEDED` 里的 `libcalc.so.1` | `dumpbin /imports caller.exe` 里的 DLL 名 |
| 函数能不能找到 | C 程序算出了 12 | 在 `/exports` 里找 `add`，再运行调用方 |

## 这些差别提醒了什么

::: warning
您把本例目录里的 `libcalc.so` 带走，却漏了它指向的文件，复制过去的可能只是一条失效的符号链接。排查时请核对 `NEEDED` 里写的名字在目标目录里能不能打开。
:::

库找到了也未必能调用。下一步咱们[追踪同一个 add](52-elf-dynsym-vs-pe-export.md)，看看要确认函数在库里有实现、别的程序也能从库里找到它，您分别该查哪张表。

## 参考

- [GNU ld：-soname 和 -rpath](https://sourceware.org/binutils/docs/ld/Options.html)
- [Microsoft Learn：用 dllexport 导出 DLL 函数](https://learn.microsoft.com/en-us/cpp/build/exporting-from-a-dll-using-declspec-dllexport?view=msvc-170)
- [Microsoft Learn：模块定义文件的 EXPORTS](https://learn.microsoft.com/en-us/cpp/build/reference/exports?view=msvc-170)

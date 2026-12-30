---
title: "把 C 和 C++ 编成 .o：三个符号和六个符号是怎么数的"
description: "C 版的 add、multiply 和 g_counter 占三个符号，.text 为 22 字节。C++ 版有 _Z3addii、_Z8multiplyii、_Z3addiii、_Z3adddd、_ZN4util6helperEi 五个函数符号，另有 g_counter，.text 为 68 字节。两版 .bss 都是 4 字节。再从 C++ 调 C 的 add，看声明如何改变链接器要找的名字。"
chapter: 17
order: 30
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
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把 C 和 C++ 编成 .o：三个符号和六个符号是怎么数的

这一篇是重读经典 C 系列的第三十案。咱们在第 50 案看过[目标文件里的符号名和重载](../linkers-loaders-and-libraries/50-objects-and-symbols.md)。这回咱们给 C++ 版多写几个函数，看看 `.o` 的符号表和代码段各有什么变化。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/30-object-file-c-vs-cpp/`，`impl.c` 和 `impl.cpp` 是咱们要对比的两个实现，`compare.sh` 会替咱们把两版各编成 `.o`，比的是大小、符号表、节区，再试 C++ 调 C 的 `.o`。用的环境是 GCC 16.2.1、x86_64、`-O2`。

## 两个实现

咱们要编的 C 版在 `impl.c`：

```c
int g_counter = 0;

int add(int a, int b) { return a + b; }
int multiply(int a, int b) { return a * b; }
```

咱们要编的 C++ 版在 `impl.cpp`：

```cpp
int g_counter = 0;

int add(int a, int b) { return a + b; }
int multiply(int a, int b) { return a * b; }

int add(int a, int b, int c) { return a + b + c; }      // 重载
double add(double a, double b) { return a + b; }         // 重载

namespace util {
    int helper(int x) { return x * 2; }
}
```

咱们在 C++ 版里多写了两个 `add` 重载和一个命名空间里的 `helper`，这是 C 没有的功能。

## 符号表

咱们看 C 版的符号表：

```text
0000000000000000 B g_counter
0000000000000000 T add
0000000000000010 T multiply
```

咱们数到三个符号。`T` 标出了 `.text` 里的两个函数，`B` 对应的是 `.bss` 里的 `g_counter`。您回头看源码，变量明明写了初值，恰好写的是零。

咱们再看 C++ 版的符号表：

```text
0000000000000000 B g_counter
0000000000000000 T _Z3addii
0000000000000010 T _Z8multiplyii
0000000000000020 T _Z3addiii
0000000000000030 T _Z3adddd
0000000000000040 T _ZN4util6helperEi
```

咱们如果只数函数，C++ 版的 `T` 有五个。可刚才数 C 版的时候，咱们把 `g_counter` 也算进去了。按同样的办法再加上一个 `B`，C++ 版就有六个符号了。下面只摘 `nm -C` 还原的函数名，咱们把地址列和全局变量那行省去了：

```text
T add(int, int)
T multiply(int, int)
T add(int, int, int)
T add(double, double)
T util::helper(int)
```

修饰名把参数类型和命名空间编进去了。咱们对照一下，`_Z3addii` 对应的是 `add(int, int)`，`_Z3addiii` 对应的是 `add(int, int, int)`，`_Z3adddd` 对应的是 `add(double, double)`，而 `_ZN4util6helperEi` 对应的是 `util::helper(int)`。三个 `add` 在 `.o` 里是三个不同的符号，链接器是分得清的。C 是没有重载的，一个名字编出来的符号只有一个，所以名字用不着修饰。

咱们再看 `g_counter`，两边给它用的都是原名。本机用的是 Itanium C++ ABI，像 `g_counter` 这样定义在全局命名空间的变量就不修饰。要是您把它放进具名的命名空间，名字就会带上命名空间的信息了。

## 节区

```text
              C       C++
.text         22      68
.data          0       0
.bss           4       4
.comment      28      28
```

咱们只摘了 `size -A` 的部分节区。`.text` 从 22 字节变成了 68 字节，里面除了新增的函数，还有为了对齐而填进去的字节。您想知道函数本身有多大，可以把编译出来的目标文件交给 `nm -CSn`，看每个函数的大小列，别把相邻入口的间距当成函数长度。

两版的 `.bss` 都是 4 字节，放的是 `g_counter`。咱们没给非零初值的可写全局变量留空间，所以 `.data` 都是 0。`.comment` 的 28 字节里能读到一样的编译器版本信息。

## C++ 调 C 的 .o

C++ 的 `int add(int, int)` 编出来是 `_Z3addii`，C 的 `add` 编出来是 `add`，而两个符号名对不上。咱们在 C++ 里调 C 的 `.o` 得写：

```cpp
extern "C" int add(int, int);
int main() { return add(1, 2); }
```

咱们写上 `extern "C"`，就是告诉编译器这个函数用 C 的链接约定，名字也就不修饰了，编出来找的是 `add`，和 C 的 `.o` 一对上，链接就过了，`main` 返回了 3。

咱们不写 `extern "C"`：

```cpp
int add(int, int);
int main() { return add(1, 2); }
```

咱们一链接，要找的是 `_Z3addii`，C 的 `.o` 里没有。您跑脚本只会看到缺失的名字，因为脚本把 `undefined reference to` 也滤掉了。咱们再看未经筛选的链接诊断，去掉前面的文件位置后是这样的：

```text
undefined reference to `add(int, int)'
```

错误信息里显示的是解修饰的名字，看起来像有 `add(int, int)` 的样子，可实际找的是 `_Z3addii`，和 `.o` 里的 `add` 对不上。您再对照第 50 案里 `c_add` 的例子，咱们把调用方向反过来了，链接器找不到定义的原因却一样。

## 一张表

```text
              C                   C++
符号名        add                 _Z3addii
重载          不支持              支持,靠修饰名区分
命名空间      没有                编进修饰名
全局变量      g_counter           g_counter(不修饰)
.text         22 字节             68 字节(多了三个函数)
调对方的 .o   C++ 调 C 要 extern "C"   C 调 C++ 要 extern "C" 包一层
```

## 这些差别提醒了什么

咱们读 `.o` 时可以拿 `nm -C` 还原 `_Z` 开头的修饰名。至于没修饰的符号，您刚才看过的 `g_counter` 就是个例子，光看名字猜不出源文件用的哪种语言。

写混编代码的时候，咱们在 C 的头文件加：

```c
#ifdef __cplusplus
extern "C" {
#endif

int add(int a, int b);

#ifdef __cplusplus
}
#endif
```

咱们用的 C 编译器没有定义 `__cplusplus`，所以预处理时就跳过了两处只给 C++ 看的内容。咱们用 C++ 编译的时候，函数声明才落到了 `extern "C"` 里面。

## 参考

- [Itanium C++ ABI 的名字修饰规则](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#mangling) 解释了 `_Z3addii` 的编码。
- [语言链接](https://en.cppreference.com/w/cpp/language/language_linkage) 解释了 `extern "C"` 和 `extern "C++"`。

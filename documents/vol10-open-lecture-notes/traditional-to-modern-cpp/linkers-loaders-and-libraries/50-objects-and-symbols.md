---
title: "目标文件里多出来的那些字母:符号名、重载和 extern C"
description: "同一个加法功能，C 编出来的目标文件里符号是 add，C++ 编出来的是 _Z3addii，c++filt 翻译回来是 add(int, int)。两个版本 add 函数的机器码一字不差，差别全在符号名。重载靠符号名区分参数类型，命名空间靠符号名里的 N…E 段，extern \"C\" 让符号回到没有修饰的 c_add，C 那边才找得到它，去掉之后链接立刻报 undefined reference。模板在每个目标文件里各实例化一份弱符号 W，两个目标文件链接到一起只剩一份。"
chapter: 17
order: 50
difficulty: intermediate
platform: host
reading_time_minutes: 10
tags:
  - host
  - cpp-modern
  - intermediate
  - 链接器
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "同一份源码，交给 C 和 C++ 两个编译器"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 目标文件里多出来的那些字母:符号名、重载和 extern "C"

这一篇是重读经典 C 系列的第五十案，头一案讲[同一份源码在两个编译器下的差别](../expert-c-programming/16-same-source-two-compilers.md)，本案参考的是《程序员的自我修养:链接、装载与库》第 3 章《目标文件里有什么》，咱们讲的符号修饰和弱符号都在它的 3.5 节里。它写给写过 C、正在项目里和 C++ 打交道的您，您手边有 gcc 或者 g++，再带上 `nm`、`c++filt`、`size` 和 `objdump` 几个工具就够了，它们都是 binutils 里自带的。读完这篇您能读出一个 C++ 符号名里编码的参数类型，说清重载和命名空间为什么没有把链接器搞乱，也知道 `extern "C"` 到底解决了什么问题。

## 机器码一样，符号名不一样

咱们用 C 和 C++ 把同一个加法功能各写了一份，两份都编译成了目标文件。C 的版本只有一个函数，C++ 的版本多写了重载、命名空间、`extern "C"` 和一个模板。

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/50-objects-and-symbols/`，咱们让 `run.sh` 一次跑完六步实验，脚本里依次是目标文件大小、符号表、修饰名还原、反汇编、模板的弱符号和 `extern "C"`。咱们的正文不按脚本顺序走，头一节咱们从反汇编看起，目标文件大小那一步脚本只是开了个头，也就不展开了。

咱们把两个版本的 `add(int, int)` 拿出来反汇编。下面贴的是 `objdump -d --no-show-raw-insn` 输出的节选，咱们在脚本里用 `awk` 从函数标签裁到 `ret`，每行的字节列不显示。C++ 那边咱们只留了头尾两条，中间七条和 C 版本是逐字节相同的，就用一行省略标注代替了:

```text
--- add_c.o ---
0000000000000000 <add>:
   0:	push   %rbp
   1:	mov    %rsp,%rbp
   4:	mov    %edi,-0x4(%rbp)
   7:	mov    %esi,-0x8(%rbp)
   a:	mov    -0x4(%rbp),%edx
   d:	mov    -0x8(%rbp),%eax
  10:	add    %edx,%eax
  12:	pop    %rbp
  13:	ret

--- add_cpp.o (取 int 版本) ---
0000000000000000 <_Z3addii>:
   0:	push   %rbp
   ...中间七条指令和上面完全相同...
  13:	ret
```

两个函数的机器码是逐字节相同的，不同的只有尖括号里的名字。C 的版本叫 `add`，C++ 的版本叫 `_Z3addii`，这个经过修饰的名字就是链接器在目标文件里找函数时用的名字。中间省去的七条指令咱们没有贴，您跑一遍 `run.sh` 就能在第四步输出里看到完整的两段。

## 读符号名

`nm` 能列出两个目标文件的符号表，每行开头那个大写字母标的是符号类型，`T` 就是放在代码段里的普通强符号，咱们再用 `c++filt` 把修饰过的名字还原成函数签名。

```text
--- add_c.o ---
0000000000000000 T add

--- add_cpp.o ---
0000000000000014 T _Z3adddd
0000000000000000 T _Z3addii
0000000000000000 W _Z5twiceIiET_S0_
0000000000000056 T _Z7use_allv
000000000000002e T _ZN4calc3addEii
0000000000000042 T c_add

--- c++filt 之后 ---
add(double, double)
add(int, int)
int twice<int>(int)
use_all()
calc::add(int, int)
c_add
```

修饰名咱们从头一个一个读，`_Z7use_allv` 末尾的 `v` 编码的是参数列表留空，没有别的新东西，咱们不多说。`_Z` 是所有 C++ 修饰名开头的两个字母。紧跟的 `3add` 指一个长度为 3 的名字 `add`，后面的 `ii` 编码两个 `int` 参数，`dd` 就是 `double` 参数的代码，它们靠的都是这几个字母。重载之所以能成立，是因为两个 `add` 在链接器眼里根本就是两个不同的符号，咱们看到的 `_Z3addii` 和 `_Z3adddd`，在它那里就是两个互不相干的名字，它不需要懂什么叫重载。`_ZN4calc3addEii` 多了一段，`N` 加上 `E` 把嵌套的名字括起来，里面的 `4calc3add` 就是长度为 4 的 `calc` 加上长度为 3 的 `add`，命名空间同样只是把名字拉长了而已。

`c_add` 这个咱们再看看，它没有开头的 `_Z`，源码里写的是 `extern "C" int c_add(int a, int b)`。`extern "C"` 告诉编译器这个函数按 C 的规则起名，参数类型也就不再编进符号里了，所以它和 C 编出来的 `add` 一样是干干净净的名字。这也意味着 `extern "C"` 函数没法重载了，两个 `c_add` 会变成同一个符号的，链接器面对它们就不知道该选哪一个了。

模板要重载怎么办，它的符号名 `_Z5twiceIiET_S0_` 里有答案，咱们一段一段看，`I` 加上 `E` 括起来的部分是模板参数，`i` 代表的是 `int`，`T_` 是返回类型引用第一个模板参数的简写，末尾的 `S0_` 引用替换表里记下的 `T_`，也就是咱们前面说过的那个返回类型。这一行前面的大写 `W` 也要留意，它标的是弱符号，弱符号是什么，下一节会说的。

## 一份模板，两个目标文件，链接后只剩一份

模板的代码不是写在某一个源文件里的，哪个源文件用到了它，编译器就会在那个源文件里实例化一份的。咱们让两个源文件都实例化 `twice<int>`，咱们把它们各编成一个目标文件:

```text
--- tu1.o ---
0000000000000000 T _Z11use_twice_1v
0000000000000000 W _Z5twiceIiET_S0_
--- tu2.o ---
0000000000000000 T _Z11use_twice_2v
0000000000000000 W _Z5twiceIiET_S0_
```

咱们看到两个目标文件里都有 `_Z5twiceIiET_S0_`，要是它们都是普通的强符号 `T`，链接器就得报重复定义了。编译器把模板实例化出来的符号标成了弱符号 `W`，链接器看到多个同名弱符号的时候只留一份，其余的丢掉。咱们把两个目标文件链接到一起，再去查链接出来的可执行文件:

```text
0000000000001146 W int twice<int>(int)
份数: 1
```

`nm` 的输出里咱们能看到，链接之后 `twice<int>` 只剩一份了，它还是弱符号的。模板的代码因此可以放在头文件里被多个源文件包含，链接的时候却不会出错。

## extern "C" 到底解决了什么

咱们再做一个 C 和 C++ 混合的工程:C++ 那边在 `add_cpp.cpp` 里提供 `c_add`，C 这边咱们让脚本临时生成一个 `call_from_c.c` 放 `caller` 去调它，`main` 放在仓库里的 `extern_c_main.c` 也用 C 写了，三个目标文件最后要链接到一起的:

```text
c_add(1,2) = 3, caller() = 3
```

跑通了。咱们把 `extern "C"` 从 C++ 源码里去掉，其余咱们一个字都不改，重新编译改动过的那个目标文件再链接:

```text
extern_c_main.c:(.text+0x1b): undefined reference to `c_add'
call_from_c.c:(.text+0xf): undefined reference to `c_add'
```

C 那边的两个目标文件要找 `c_add`，C++ 这边编译出来的却是 `_Z5c_addii`，链接器拿着两个对不上的名字，就只能报找不到了。`extern "C"` 让 C++ 的函数在符号表里用一个 C 也认得的名字，问题就解决了。咱们给 C++ 库写 C 接口的时候，头文件通常是这样写的:

```cpp
#ifdef __cplusplus
extern "C" {
#endif
int c_add(int a, int b);
#ifdef __cplusplus
}
#endif
```

这一步咱们用到的 `__cplusplus` 宏只有 C++ 编译器才定义，所以 C 编译器看到一个普通的声明，C++ 编译器看到的是包在 `extern "C"` 里的声明，一份头文件两边就都能用了。

## 这一案带走了什么

这一案咱们看下来，两个目标文件的机器码相同而符号名不同，这就是 C 和 C++ 目标文件最根本的一处差别了。重载和命名空间都只是改了符号名，链接器从头到尾认的也只是名字。模板靠的是弱符号让多份实例在链接时合成一份。`extern "C"` 让 C++ 的函数放弃重载，换回来一个 C 也认得的名字。符号名的编码规则叫 ABI，x86-64 Linux 上的 GCC 遵循 Itanium ABI，Windows 上的 MSVC 用的是另一套，同样的 `add(int, int)` 在那边的修饰名长得就不一样了，笔者的机器上没有 MSVC，具体的样子没验证过，规则是不同的，道理是一样的。

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/50-objects-and-symbols/`，`run.sh` 一跑起来就是全部六步了，默认用的是 GCC 配 `-O0`，您要换编译器的话改脚本开头的 `CC` 和 `CXX` 两个变量就行，符号名多半是会变的，那是 ABI 不同的缘故。[下一案](51-so-and-dll.md)还是这本书，把同一个库分别构建成 Linux 共享库和 Windows DLL。数组传参的那一组在《C 和指针》一本里，第 04 案起头。

## 参考

- [Itanium C++ ABI:Name Mangling](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#mangling)
- [binutils 的 nm 手册](https://sourceware.org/binutils/docs/binutils/nm.html)
- [《程序员的自我修养:链接、装载与库》](https://book.douban.com/subject/7231253/)里讲目标文件符号表的一章

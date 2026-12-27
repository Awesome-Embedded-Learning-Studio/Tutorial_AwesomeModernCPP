---
title: "给 RISC-V 编译第一个 C++ 函数"
description: "用 Clang 把同一个加法函数编译给本机和 RV64，对照两份机器码，再从空目录写出内核的 CMake 工程，检查 KernelMain 的目标文件。"
chapter: 1
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给 RISC-V 编译第一个 C++ 函数

上回咱们[把参考工程里的关机请求换成了 `return`](./01-first-boot.md)，重新编译了一下，QEMU 模拟的 RISC-V 处理器就跑到了咱们改过的代码。可您回头看看，当时咱们在哪儿敲的编译命令？在 Windows 上开的那个 Ubuntu 终端里。笔者手边的电脑用的压根儿就不是 RISC-V 处理器。

那咱们平常写个 `return left + right;`，编译器到底给哪台电脑编译呢？您会写一个加法函数，手边有上回装好的 Clang 和 LLVM 工具，咱们就能把两份指令摆到一块儿看看，连 QEMU 都不用开了。等弄明白了，咱们再从空目录写起，把内核里的 `KernelMain` 编译出来。

## 在 Ubuntu 里算一下 19 加 23

请您在 WSL2 的 Ubuntu 24.04 终端里敲下面两行。咱们用 `uname -m` 看 Linux 报的处理器架构，再用 `-dumpmachine` 看 C++ 编译器 `clang++` 默认选的是哪个平台。

```bash
uname -m
clang++ -dumpmachine
```

笔者这里分别是：

```text
x86_64
x86_64-pc-linux-gnu
```

您看第二行的开头和第一行是一样的，都是咱们平常说的 x86-64。后面还跟着个眼熟的 `linux`。难怪咱们平时也没交代过要给谁编译，编出来的程序就能在 Linux 下运行了。您要是用的另一种处理器，比如第一行出来的是 `aarch64`，那待会儿本机的指令跟笔者的就不一样了，给 RISC-V 编译的命令还是一样的。

加法函数就不往内核里塞了。咱们用 `mkdir` 建个空目录 `mine` 留给手写工程，另外建个做实验的目录 `lab/add`。加了 `-p` 以后，中间缺的那层目录也会一块儿建好。您用 `cd` 进到做实验的目录里，就可以用 nano 新建 `add.cpp` 了。

```bash
mkdir -p ~/cppos-lab/mine ~/cppos-lab/lab/add
cd ~/cppos-lab/lab/add
nano add.cpp
```

咱们在 `add.cpp` 里就写这么一个函数：

```cpp
extern "C" unsigned long add(unsigned long left, unsigned long right)
{
    return left + right;
}
```

您按 `Ctrl+O` 保存，看到下方的文件名就按回车确认，再按 `Ctrl+X` 就回到命令行了。后面咱们每次用 nano 都这么保存退出。

函数前面的 `extern "C"` 让咱们待会儿能在编译结果里按原名找到 `add`，您照样可以在函数体里写 C++。等咱们[从汇编里调用 C++ 函数](./04-call-cpp.md)，再看看去掉它有什么区别。

平常咱们写个小程序，大概顺手就把 `main` 写在下面了。这回笔者想把加法单独编译一份，待会儿换处理器的时候，就用不着连打印结果的代码也带过去了。请您另开一个文件。

```bash
nano main.cpp
```

您在 `main.cpp` 里把 `add` 的声明写上，告诉编译器咱们要调用的函数收什么参数，返回什么。`%lu` 对应的正好是这里要打印的 `unsigned long`。

```cpp
#include <cstdio>

extern "C" unsigned long add(unsigned long left, unsigned long right);

int main()
{
    std::printf("%lu\n", add(19, 23));
    return 0;
}
```

您保存退出后，咱们就在同一个目录里逐行敲：

```bash
clang++ -std=c++23 -O2 -c add.cpp -o linux.o
clang++ -std=c++23 main.cpp linux.o -o demo
./demo
```

您应该能看到：

```text
42
```

咱们在头一行里用 `-std=c++23` 选了 C++23，又用 `-O2` 打开了编译器的优化，方便待会儿看清加法的指令。这里的 O 是大写字母。您再看小写的 `-o`，它后面跟着要写出来的文件名。咱们两次都写了 `-o`，怎么一个写出了 `linux.o`，另一个写出来的 `demo` 就能运行呢？

您把目光往前挪一点，头一行多了个 `-c`。加了 `-c`，Clang 把编译出来的机器指令连同函数名等信息写进 `linux.o` 就停了。咱们管它叫**目标文件**。哪怕您还没写 `main`，也不妨碍咱们单独编译 `add.cpp`。

第二行咱们没有写 `-c`，所以 Clang 编译完 `main.cpp`，还会请链接器把分开编译的代码合起来。比如咱们在 `main` 里调用了 `add`，链接器就能在 `linux.o` 里找到它的实现。算上启动程序要用的代码，再链接上提供 `printf` 的库，咱们才有了能在当前目录下用 `./demo` 运行的程序。

## 加法编译出来居然没看见 add 指令

刚才既然单独留了一份 `linux.o`，咱们不妨看看里面到底写了什么。您给 `llvm-objdump` 加上 `-d` 选项，它就能把文件里的机器指令翻成咱们能读的汇编代码。咱们管这个过程叫反汇编。

```bash
llvm-objdump -d linux.o
```

笔者这里的 `add` 函数就两条指令：

```text
0000000000000000 <add>:
       0: 48 8d 04 37                  	leaq	(%rdi,%rsi), %rax
       4: c3                           	retq
```

欸，咱们明明写的是加法，怎么除了函数名，下面连个 `add` 都没见着呢？您看 `leaq` 后面那对括号，里面的 `%rdi` 和 `%rsi` 是两个寄存器。咱们可以把数暂存在处理器里的寄存器中。比方说刚才咱们调用 `add(19, 23)`，进函数时 `%rdi` 里放的就是 19，`%rsi` 里放的就是 23。

`leaq` 本来的用处是算地址。咱们算地址的时候也经常要把两个数加起来，编译器就借它做了这个加法，把和放进了 `%rax`，并没有去读那个地址里的东西。等函数执行了 `retq` 返回，调用者就从 `%rax` 里取走了 42。您要是看到编译器选了别的指令，也不用特意把版本换成笔者的。

现在咱们连 `add.cpp` 都不用再打开，就在刚才的 `~/cppos-lab/lab/add` 里换个目标再编译一次。下面头两行末尾的反斜杠表示命令还没写完，您敲完反斜杠就按回车，中间别多敲了空格。

```bash
clang++ --target=riscv64-unknown-elf \
    -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o rv64.o
llvm-objdump -d rv64.o
```

这回笔者看到了 `add` 指令：

```text
0000000000000000 <add>:
       0: 952e         	add	a0, a0, a1
       2: 8082         	ret
```

您比较一下冒号后面的数字，刚才的 `48 8d 04 37` 变成了 `952e`。就连后面用来返回的指令，处理器要读的机器码都换了。咱们在 x86-64 的 Linux 上运行编译器，编出来的代码却要拿到另一个平台上运行。咱们刚才做的事就叫**交叉编译**。<RefLink :id="1" preview="Clang 怎样选择交叉编译的目标平台" />

管这件事的是 `--target=riscv64-unknown-elf`。咱们选的是 64 位的 RISC-V（简写成 RV64），中间的 `unknown` 表示没指定厂商。您跟开头的 `x86_64-pc-linux-gnu` 比一下，`linux` 也不见了。咱们要给没有操作系统的环境编译，生成的文件用 ELF 格式来存放代码。您可别看到 ELF 就以为文件能直接运行，刚才的 `linux.o` 也用这个格式，咱们还得看里面装的是什么。

## 谁规定要把 19 放进 a0 呢

假设咱们要请 RV64 上的 `add` 也算一次，您会把 19 放在哪儿？光看 C++ 的函数声明，您可找不到 `a0` 这个名字。

按 RV64 上的约定，调用者要把咱们传的 19 和 23 分别放进 `a0` 和 `a1`。您读 `add a0, a0, a1` 的时候，可以把它写成咱们熟悉的 `a0 = a0 + a1`。所以进函数时 `a0` 里放的是 19，等到 `ret` 返回的时候，调用的人再去读 `a0`，拿到的就是 42 了。这里咱们是顺着指令算的，还没在 RISC-V 上跑过咱们写的函数。<RefLink :id="2" preview="RISC-V 函数怎样传递整数参数和返回值" />

您在一个文件里写 `main`，笔者在另一个文件里写 `add`，两边各编译各的。假如笔者把和放进了 `a1`，您还去 `a0` 里拿，那您拿回去的很可能还是原来那个 19。所以哪怕两边根本没看过对方的源码，咱们也得约好函数怎么传参、怎么返回。咱们说的应用程序二进制接口（ABI）里，就包括了这些约定。

咱们在命令里用 `-mabi=lp64` 选了 RISC-V 的整数调用约定。按 LP64 的规定，您写的 `long` 和指针都占 64 位，而 `int` 占 32 位。那旁边长长的一串 `-march` 又管什么呢？

咱们做个小改动就看得出来了。请您去掉 `rv64imac` 末尾的 `c`，其余的编译选项都不动。为了回头能比较，咱们把结果另存到 `wide.o`。

```bash
clang++ --target=riscv64-unknown-elf \
    -march=rv64ima_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o wide.o
llvm-objdump -d wide.o
```

咱们把 `wide.o` 的反汇编跟刚才的 `rv64.o` 比一比，您还能在原来的位置找到 `ret` 吗？

```text
0000000000000000 <add>:
       0: 00a58533     	add	a0, a1, a0
       4: 00008067     	ret
```

您看最左边的数字，原来 `ret` 离函数的开头只有 2 个字节，现在隔了 4 个字节。两个加数还调了个位置，可咱们照样从 `a0` 和 `a1` 里取数，算完了也照样把和放回 `a0`。刚才去掉的 `c` 允许编译器用 16 位的压缩指令。咱们把它去掉，这里两条指令就都得用 32 位来写了。

处理器能执行的指令合在一起，咱们就叫它指令集。`-march` 指定了编译器可以选用哪些指令。除了刚才试过的 `c`，您还能在里面找到基本整数指令 `i`、乘除法扩展 `m` 和原子操作扩展 `a`。

后面跟的 `zicsr` 让咱们能用指令读写控制和状态寄存器，`zifencei` 则提供了 `fence.i`。比方说咱们刚改过内存里的代码，就可以用它让当前处理器核取到改过的指令。咱们只算个加法，倒是用不上后面这两项。

## 那把 main.cpp 也编译过去呢

请您回头看看 `main.cpp`。加法算完了，咱们还干了一件事，调用 `std::printf` 往终端上打了一行字。Linux 下咱们已经有了库里的 `printf` 实现，程序启动的时候也有标准输出供它写。可上回咱们启动的就是内核，下面哪儿还有一个 Linux 替咱们把这行字送到终端呢？

刚才打印出 42 的程序用的是 C++ 所说的宿主环境（hosted）。咱们写内核时加上 `-ffreestanding`，就请 Clang 改按独立环境（freestanding）来编译了，代码可以在没有操作系统的地方运行。在 C++23 的独立环境下，到底怎么启动程序、要不要定义 `main`，得看咱们用的具体实现。咱们这个工程会自己写启动代码，去调用自己起名的 `KernelMain`。<RefLink :id="3" preview="C++ 的独立实现对 main 和标准库有哪些要求" />

那咱们是不是连标准库也不能用了呢？笔者建议您在刚才的实验目录里再写几行试试。

```bash
cd ~/cppos-lab/lab/add
nano traits.cpp
```

这回咱们在 `traits.cpp` 里用标准库提供的 `std::is_unsigned_v`，看看刚才用的 `unsigned long` 是不是无符号类型。外面咱们还套了个 `static_assert`，要是判断的结果为假，您在编译的时候就能看到报错。

```cpp
#include <type_traits>

static_assert(std::is_unsigned_v<unsigned long>);
```

咱们仍旧给本机编译，不过这回加上了独立环境的选项。加了 `-fsyntax-only`，Clang 检查完代码就停了，连目标文件都省了。您紧接着用 `echo $?` 看上一条命令的退出状态。

```bash
clang++ -std=c++23 -ffreestanding -fsyntax-only traits.cpp
echo $?
```

笔者这边没有报错，第二行打印了：

```text
0
```

咱们只问了一个类型的问题，编译器读完头文件就能回答了，哪儿用得着等程序跑起来呢？C++23 要求独立实现也得提供一部分标准库，`<type_traits>` 就是其中的一个头文件，而平常咱们用来打印的 `std::printf` 就没有这样的保证了。

不过您在刚才的命令里补上 `--target` 再试试：

```bash
clang++ --target=riscv64-unknown-elf -std=c++23 -ffreestanding -fsyntax-only traits.cpp
```

笔者这里反倒报错了，头一行写的是：

```text
traits.cpp:1:10: fatal error: 'type_traits' file not found
```

::: warning
您要是也看到了这一行，不用给内核添上 Ubuntu 本机的头文件路径。咱们装的 Clang 能生成 RV64 指令，可这不表示咱们还装好了配套的 RV64 C++ 标准库。换了目标以后，笔者这里就没找到对应的头文件。要是您已经装过配套的库，可能就看不到这个报错了。两边都不影响咱们往下写内核。<RefLink :id="4" preview="Clang 的独立编译选项和仍需提供的运行库支持" />
:::

就算找到了头文件，咱们也得看看代码运行时要用到什么。比如 `printf` 的声明找着了，链接时还要有它的实现，运行时还得有地方能写出字符。等咱们[给内核写字符输出](./07-console.md)，您就能看到这个字最后交给了谁。

## 从空目录写起

实验目录里的文件就留在那儿。咱们回到开头建的 `mine`，在 `boot` 里写启动时要执行的代码，在 `cmake` 里放工程的编译设置。您用 `pwd` 看一眼当前位置，打印出来的路径应该以 `cppos-lab/mine` 结尾，别改了上回已经跑通的 `reference`。

```bash
cd ~/cppos-lab/mine
pwd
mkdir -p boot cmake
nano boot/kernel.cpp
```

咱们在 `boot/kernel.cpp` 里只写下面两行。上回您亲手把关机改成了返回，这回连打印也不做了，咱们就看看一个空函数编译完还剩什么。

```cpp
extern "C" void KernelMain() {
}
```

回想一下咱们刚才给 RV64 编译加法的命令，光是 `-march` 就写了两种。等启动代码也写好了，您总不想每添一个文件，都得记着把 `-march` 里的 `c` 补回去吧。咱们把这些选择写进 CMake 工程，往后让 Ninja 替咱们调用编译器。

### CMake 拿什么编译器去试

请您在 `~/cppos-lab/mine` 里新建 `cmake/compiler.cmake`。

```bash
nano cmake/compiler.cmake
```

请您写入下面的全部内容：

```cmake
# 在 project() 探测编译器之前选好工具。内核不依赖 Linux 的启动文件。
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_ASM_COMPILER clang)
set(CMAKE_CXX_COMPILER_TARGET riscv64-unknown-elf)
set(CMAKE_ASM_COMPILER_TARGET riscv64-unknown-elf)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
```

咱们在 CMake 里用 `set` 给变量赋值。开头的 `Generic` 表示咱们不指定具体的操作系统，目标处理器选的是 `riscv64`。您看下面的 `CXX` 和 `ASM`，前者是咱们要用 `clang++` 编译的 C++，后者是交给 `clang` 处理的汇编。因为两边用的是同一个目标平台，所以刚才 `--target` 后面的名字写了两遍。

中间那句 `STATIC_LIBRARY` 倒值得咱们停一下。CMake 启用 C++ 的时候，会拿一小段代码试试咱们选的编译器。按默认的做法，试编译还得把编译出来的目标文件链接成可执行文件。可咱们能编译 `add.cpp`，哪能保证手边就有链接 RV64 程序用的启动文件和库呢？所以咱们把这类试编译改成生成静态库，也就是把目标文件打个包就行了。您别把试编译和编译内核弄混了，待会儿咱们还得单独交代内核要生成什么。<RefLink :id="5" preview="如何让 CMake 的源码试编译不必链接可执行文件" />

后面咱们要求编译器支持 C++23，不让 CMake 悄悄换成旧的标准，也不选带编译器扩展的标准模式。因为没用上 C++ 的模块，咱们就把模块依赖扫描关了。末尾的 `ON` 则让 CMake 把各个源文件的编译命令写进 `build/compile_commands.json`，回头您就能查到实际用了哪些选项。

### 哪些选项要给汇编也带上

接下来咱们新建 `cmake/rv64.cmake`。

```bash
nano cmake/rv64.cmake
```

请您写入下面的内容。最后一行的选项有点多，哪怕在 nano 里已经看不到开头了，您也得把双引号里的内容写在同一行，末尾的右括号可别漏了。

```cmake
add_library(rv64 INTERFACE)
target_include_directories(rv64 INTERFACE "${PROJECT_SOURCE_DIR}")
set(isa -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${isa} -mcmodel=medany -g -Wall -Wextra -Werror
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")

```

咱们明明在写编译选项，怎么上来就要 `add_library` 呢？这里笔者用 `INTERFACE` 建了一个叫 `rv64` 的接口库。咱们没给它添任何源文件，您也找不到一个叫 `rv64` 的库文件。它有什么用呢？比方说第二行把工程的根目录加进了头文件搜索路径，往后哪个构建目标用上了 `rv64`，咱们在它的源码里就能从工程根目录算起写头文件的路径了。

请您看 `set(isa ...)` 这一行。咱们把指令集和 ABI 选项收在了变量 `isa` 里，还加了个 `-mno-relax`，不让工具在链接时把一些指令组合改写成更短的形式。等咱们回头拿写过的汇编跟反汇编对照，就少了一处变化。下一行的 `${isa}` 会把这一组选项放回编译命令里。

紧挨着的 `-mcmodel=medany` 管的是怎么找地址。比如咱们在启动代码里要找到一个全局变量，可以从当前指令所在的地址出发，加上到那个变量的距离。您可别把 `any` 理解成隔多远都够得着，能覆盖的距离大约是前后各 2 GiB。咱们后面给内核安排的代码和数据离得很近。<RefLink :id="6" preview="RISC-V 的 medany 寻址范围" />

咱们还用 `-g` 留下调试信息，好让调试器把指令跟对应的源码行对起来。`-Wall` 和 `-Wextra` 打开了两组警告，再加上了 `-Werror` 以后，原本只会收到警告的代码也编译不过去了。这几项和前面的架构选项，咱们给 C++ 和汇编都带上。

您再看末尾的 `COMPILE_LANGUAGE:CXX`，只有编译 C++ 的时候，CMake 才会带上后面用分号隔开的选项。比如 `-O2` 和 `-ffreestanding` 咱们已经试过了，换成手写的汇编，也就用不着让 C++ 编译器去优化那段代码了。

后面几个 `-fno-` 是笔者给这个小内核做的取舍。咱们暂时不用异常和运行时类型识别，就写了 `-fno-exceptions` 和 `-fno-rtti`。栈保护检查失败时要有配套的处理函数，咱们还没写，所以用 `-fno-stack-protector` 关掉这项检查。您写普通应用可别跟着把它关了。

还有个名字特别长的 `-fno-threadsafe-statics`。比如咱们在函数里写了个 `static` 变量，它的初值要等函数跑起来才能算出来。平常一个线程正在初始化它的时候，另一个线程也跑到了这里，就得等前一个线程把它初始化完了才能往下走。咱们的启动代码里还没有多个线程，也没有配套的线程同步实现，就不让编译器为这件事加同步了。以后您要让多个线程同时进来，可就得重新考虑了。

剩下的几项，咱们等看到文件内容就好理解了。`-msmall-data-limit=0` 让编译器别把占用空间很小的变量另放一处。`-ffunction-sections` 和 `-fdata-sections` 则让编译器把函数和数据分别放到各自的节里。咱们说的节，就是目标文件里有名字的一块内容。待会儿您能直接看到 `KernelMain` 所在的节名。

### 只编译 KernelMain

现在咱们可以在工程根目录新建 `CMakeLists.txt` 了。请您留意文件名里的大写字母。

```bash
cd ~/cppos-lab/mine
nano CMakeLists.txt
```

您把下面几行写进去就可以保存退出了。

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
add_library(kernel_objects OBJECT boot/kernel.cpp)
target_link_libraries(kernel_objects PRIVATE rv64)
```

开头咱们要求 CMake 至少是 3.22 版。请您留意 `project` 前面的 `CMAKE_TOOLCHAIN_FILE`，咱们在这里指定了工具链文件，也就是刚才选编译器的 `compiler.cmake`。`${CMAKE_CURRENT_SOURCE_DIR}` 是 CMake 正在处理的源码目录，在咱们这里就是 `~/cppos-lab/mine`。

怎么 `rv64.cmake` 又放到 `project` 后面去了呢？因为 CMake 读到 `project` 就要启用咱们指定的 C++ 和汇编，咱们得赶在它探测编译器之前告诉它工具链文件在哪儿。而 `rv64.cmake` 用到了工程根目录 `PROJECT_SOURCE_DIR`，咱们等 `project` 把工程建好了，才用 `include` 读进来设置头文件的搜索路径。

这次您看到的 `add_library` 后面跟着 `OBJECT`，意思是把 `boot/kernel.cpp` 编译成目标文件就够了，咱们给这个构建目标起名叫 `kernel_objects`。末尾那句虽然带了个 `link`，在这里咱们用它让 `kernel_objects` 取得 `rv64` 的编译设置。咱们加上 `PRIVATE`，表示 `rv64` 的编译选项只给 `kernel_objects` 自己用，不再传给用它的其他目标。咱们可没要求 CMake 链接出可执行文件。<RefLink :id="7" preview="CMake 中 OBJECT 和 INTERFACE 各生成什么" />

## 空函数里还剩下一条指令

咱们来编译一下。配置的时候，`-S .` 指定当前目录就是咱们的源码目录，`-B build` 让 CMake 把构建用的文件写到 `build` 里，`-G Ninja` 则选用了 Ninja。到了 `cmake --build` 这一步，咱们多带了个 `--verbose`，请它把实际执行的命令也打印出来。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build --verbose
```

您找一下编译 `boot/kernel.cpp` 的那一行，里面应该有咱们手敲过的 `--target=riscv64-unknown-elf` 和 `-c`。要是您又跑了一遍，Ninja 发现要编译的文件没变，就不会再编译了。咱们可以用下面这行从刚才留的记录里找，`grep` 会打印所有含有 `kernel.cpp` 的行。

```bash
grep 'kernel.cpp' build/compile_commands.json
```

光看命令还不过瘾，咱们得看看文件。笔者这里生成的文件叫 `kernel.cpp.obj`，您那里也可能叫 `kernel.cpp.o`。咱们用 `find` 在 `build` 下按名字找，中间的 `-o` 表示“或者”。您看 `find` 外面还有一层 `$(...)`，这样咱们就能把找到的路径存进 Bash 变量 `obj` 里，用 `echo` 就能看到它的内容了。

```bash
obj=$(find build -name kernel.cpp.o -o -name kernel.cpp.obj)
echo "$obj"
```

笔者这里找到了一份：

```text
build/CMakeFiles/kernel_objects.dir/boot/kernel.cpp.obj
```

如果您看到的是空行，得回头看刚才的编译有没有报错。如果找到了好几行，请您核对编译命令里 `-o` 后面的路径，把下面两行里的 `"$obj"` 都换成编译器实际写入的路径。只找到一份的就不用改了。咱们用 `llvm-readelf -h` 看 ELF 文件头，再像刚才看加法的时候一样，把函数里的指令读出来。

```bash
llvm-readelf -h "$obj"
llvm-objdump -d "$obj"
```

文件头里咱们找这两行：

```text
  Type:                              REL (Relocatable file)
  Machine:                           RISC-V
```

`Machine` 这一行告诉咱们，这次确实编译给了 RISC-V。您再往上看，还能找到 `Class` 一栏的 `ELF64`。`REL` 表示咱们得到的是可重定位文件。里面的代码要放到内存里的什么位置，咱们还可以留给链接器来决定。

那 `KernelMain` 呢？咱们看第二条命令的输出：

```text
Disassembly of section .text.KernelMain:

0000000000000000 <KernelMain>:
       0: 8082         	ret
```

您看开头的节名就叫 `.text.KernelMain`。咱们连一句 `return` 都没写，编译器却给咱们留了一条 `ret`。您回头翻翻 RV64 的加法函数，末尾的机器码也是 `8082`。刚才咱们还得把和算好再回去，空的 `KernelMain` 连这点事儿都省了。

不过这儿的 `0` 只是 `ret` 在节里的偏移，您可别照着它让处理器去地址 0 取指令。咱们现在还没有 `build/kernel.elf`，也还没写调用 `KernelMain` 的代码。请您把 `mine` 里的文件都留着，下一篇咱们就来[给内核安排加载地址，写出内核的入口 `_start`](./03-link-kernel.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="The Clang Team" title="Cross-compilation using Clang" url="https://clang.llvm.org/docs/CrossCompilation.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
<ReferenceItem :id="3" author="cppreference" title="Freestanding and hosted implementations" url="https://en.cppreference.com/cpp/freestanding" />
<ReferenceItem :id="4" author="The Clang Team" title="Clang Compiler User’s Manual: Freestanding Builds" url="https://clang.llvm.org/docs/UsersManual.html#freestanding-builds" />
<ReferenceItem :id="5" author="Kitware" title="CMAKE_TRY_COMPILE_TARGET_TYPE" url="https://cmake.org/cmake/help/latest/variable/CMAKE_TRY_COMPILE_TARGET_TYPE.html" />
<ReferenceItem :id="6" author="RISC-V International" title="Code models" url="https://docs.riscv.org/reference/abi/v1.0/riscv-elf-code-models.html" />
<ReferenceItem :id="7" author="Kitware" title="add_library" url="https://cmake.org/cmake/help/latest/command/add_library.html" />
</ReferenceCard>

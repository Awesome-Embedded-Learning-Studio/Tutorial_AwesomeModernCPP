---
title: "谁来调用全局对象的构造函数？"
description: "让全局对象给 witness 写入 42，读懂链接脚本对 .init_array 的检查，再用 constinit 准备初值，在 KernelMain 里亲手完成写入。"
chapter: 1
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 谁来调用全局对象的构造函数？

[上回咱们在进入 C++ 之前给全局变量 `witness` 清了零](./05-zero-bss.md)，在 GDB 里也看到了它的初值是 0。可是笔者想给一个全局对象的成员填上 42，哪怕咱们让循环里的 `sd zero` 多执行一万次，写进去的也还是 0 啊。

要是您写过 C++ 的构造函数，恐怕已经有主意了。咱们给构造函数传个 42，用它初始化对象的成员。笔者还想在构造函数里添一句 `witness = value;`。上回咱们费了半天劲才把 `witness` 清成了 0，眼下能往里面写 42 的就只有构造函数。这样咱们在 `KernelMain` 的入口停下来，看看 `witness` 变成了几，不就知道构造函数跑过没有了吗？

可惜笔者还没来得及打开 GDB，链接器就报错了。请您打开 WSL 里的 Ubuntu，咱们用上一回的工程把这个错做出来。等内核又能启动了，咱们还要在 GDB 里把两个 42 都找出来，看看它们分别是什么时候有的。

## 给构造函数加一行赋值

如果您还停在上一回的调试器里，咱们就在 GDB 里输入 `kill`。等您答了 `y` 确认以后，再输入 `quit` 就退出调试器了。另一个窗口里的 QEMU 也结束了以后，请您检查一下 `boot/boot.S`。上回咱们为了做对照写进去的 `nop`，得改回原来的 `sd zero, 0(t0)`。

咱们要故意把工程改到链接不过的地步，笔者打算在 `lab` 里单独做这个实验。请您在 Ubuntu 的命令行里输入下面几行。`mkdir` 要建的是一个新目录，如果它说 `static-init` 已经存在了，请您停下来给这个实验换个目录名，后面用到这个路径的地方也跟着改，免得盖掉原来的文件。

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab
mkdir ~/cppos-lab/lab/static-init
```

咱们用 `cp` 复制文件，加上 `-r` 就能把目录里的内容也一起复制过去了。笔者特意没带上 `build`，因为 CMake 在里面记下了原工程的路径。咱们另外存一份还没改过的 `kernel.cpp`，等会儿您想退回上一回的写法就用得上了。

```bash
cp -r CMakeLists.txt boot cmake kernel scripts ~/cppos-lab/lab/static-init/
cd ~/cppos-lab/lab/static-init
cp boot/kernel.cpp before.cpp
nano boot/kernel.cpp
```

请您在 nano 里把光标移到第一行，反复按 `Ctrl+K` 就能剪掉原来的各行了。把下面的 C++23 代码写进去以后，咱们按 `Ctrl+O` 保存。等您按回车确认了文件名，再按 `Ctrl+X` 就退出了。

```cpp
#include <stdint.h>

volatile uint64_t witness;

struct BootValue {
    uint64_t value;
    BootValue(uint64_t n) : value(n) {
        witness = value;
    }
};

BootValue boot_value{42};

extern "C" void KernelMain() {
    (void)witness;
}
```

您找一下小写的 `boot_value`。咱们在第 12 行才定义了这个全局对象，前面大写开头的 `BootValue` 是它的类型。要是您只写到了结构体末尾的 `};`，咱们连存这个 42 的对象都还没有。现在咱们有了 `boot_value`，花括号里的 42 就传给了构造函数的参数 `n`。

咱们把构造函数从冒号那里读下去。`value(n)` 用 `n` 初始化了这个对象自己的成员 `value`，进了函数体以后才有 `witness = value;` 这句赋值。为什么笔者非要多写一句呢？假如文件里本来就有个 42，您把它装进内存再去读，读到的当然也是 42。光看成员的值，咱们可分不出处理器执行过哪些指令。现在多了一次对 `volatile` 变量的写入，编译器就得保留这个动作了。

咱们没动 `KernelMain`，它仍然只读一次 `witness` 就返回了。请您回到终端里构建一下：

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

笔者用 Clang 和 LLD 23.1.7 得到的末尾几行是这样的。

```text
ld.lld: error: kernel requires constant initialization
clang++: error: linker command failed with exit code 1 (use -v to see invocation)
ninja: build stopped: subcommand failed.
```

请您往上翻到 `Linking CXX executable kernel.elf` 所在的那一行。到这里 Clang 已经把 C++ 源文件编译成目标文件了，轮到链接器 `ld.lld` 用它和汇编的目标文件生成内核时，咱们才看到了这句“内核要求常量初始化”。这话怎么有点眼熟？

## 链接器怎么知道咱们写了构造函数

咱们回头看一下[写链接脚本时给 `.data` 和 `.bss` 安排位置的那一段](./03-link-kernel.md)。笔者把夹在中间的两行摘了出来，您不用改 `scripts/kernel.ld`。

```ld
    .init_array : { KEEP(*(.init_array*)) }
    ASSERT(SIZEOF(.init_array) == 0, "kernel requires constant initialization")
```

好嘛，连报错的英文都是咱们自己写的。`ASSERT` 要求括号里逗号前面的条件成立，否则链接器就报出双引号里的那句话。可咱们明明只让它检查了一个叫 `.init_array` 的节占不占地方，哪儿提到构造函数了？

请您把刚刚编译出来的目标文件拿出来看一眼。咱们给 `llvm-readelf` 加上大写的 `-S` 看各个节的信息，再用 `llvm-objdump -r` 看链接器还得往哪些地方填地址。要是您的工具找不到这个文件，请回头看构建输出里 `Building CXX object` 后面的名字，把下面两行中 `build/` 后面的部分换成那个名字。

```bash
llvm-readelf -SW build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
llvm-objdump -r build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
```

在第一条命令的输出里，笔者找到了相邻的两行。

```text
  [ 7] .init_array       INIT_ARRAY      0000000000000000 000060 000008 00  WA  0   0  8
  [ 8] .rela.init_array  RELA            0000000000000000 000bc0 000018 18   I 29   7  8
```

您对着表头往下看，`.init_array` 那行的 `Size` 是 `000008`。咱们这里的函数地址正好占 8 个字节，这个节里留了一个位置用来放初始化函数的地址。可是连函数自己的地址都还没定下来，编译器又怎么知道该填哪个数？

这就要看 `.rela.init_array` 了。咱们管里面的内容叫重定位记录，它告诉链接器等地址定下来了该往哪里填什么。刚才第二条命令的输出很长，您找到下面这个小标题就可以了。

```text
RELOCATION RECORDS FOR [.init_array]:
OFFSET           TYPE                     VALUE
0000000000000000 R_RISCV_64               _GLOBAL__sub_I_kernel.cpp
```

咱们从左往右读。`OFFSET` 一栏的 0 说的是从 `.init_array` 的开头算起，偏移了 0 个字节。原来链接器要把最右边这个函数的地址填到第一项里去。可是笔者没写过这么个函数。咱们叫 `llvm-objdump` 把它的指令也读出来看看。

```bash
llvm-objdump -d build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
```

在 `KernelMain` 的反汇编下面，笔者还看到了这段代码。

```text
0000000000000000 <_GLOBAL__sub_I_kernel.cpp>:
       0: 00000517     	auipc	a0, 0x0
       4: 00050513     	mv	a0, a0
       8: 02a00593     	li	a1, 0x2a
       c: e50c         	sd	a1, 0x8(a0)
       e: e10c         	sd	a1, 0x0(a0)
      10: 8082         	ret
```

`0x2a` 就是十进制的 42。咱们在 `li` 那一行把它放进了寄存器 `a1`，紧跟着的两条 `sd` 又把同一个数写到了相隔 8 字节的两个地方。您回头看看构造函数里的 `value(n)` 和 `witness = value;`，这回 Clang 把两处写入都放进了这个初始化函数里。换个版本的编译器，函数名和指令排法可能就不一样了。

咱们现在就能读懂刚才摘出来的 `.init_array` 那一行了。`*(.init_array*)` 要把各个目标文件里名字以 `.init_array` 开头的节收进来，外面还包了一层 `KEEP`。哪怕咱们的内核从来没用过 `.init_array`，链接器清理没用到的节时也得留下它。结果咱们收进来了 8 个字节，当然就过不了下面那个等于 0 的检查了。

## 这张表本来是给谁备的

您再看一眼上面的 `ret`。初始化函数倒是知道怎么返回了，可咱们在哪儿调用过它？翻到 ELF 文档里对 `.init_array` 的说明，咱们会发现里面放的是一个函数指针数组。每一项都指向一个不带参数、没有返回值的初始化函数。<RefLink :id="1" preview="ELF 对 .init_array 中的函数指针及其调用方式的说明。" />

您要是写过单片机上的程序，说不定用过嵌入式工具链常带的 C 运行库 newlib。要是咱们编译 newlib 的时候启用了对初始化数组的支持，就能在 `__libc_init_array` 里找到调用初始化函数的循环了。笔者把处理 `.init_array` 的三行摘了出来，您看看最后一行调用的是谁：

```c
  count = __init_array_end - __init_array_start;
  for (i = 0; i < count; i++)
    __init_array_start[i] ();
```

这几行里用到的 `__init_array_end` 和 `__init_array_start`，在 newlib 的源码里只是两个 extern 声明，旁边的注释写得明白（原文是 These magic symbols are provided by the linker），说是链接器提供的。您要让这套循环跑起来，就得在链接脚本里给表的两头各起一个名字，链接器再把两端的位置填进去。咱们跟着它走一遍就能看清，函数拿两头一减就得出了表里的项数，而后再从第一项挨个调到最后一项。<RefLink :id="2" preview="newlib 的 __libc_init_array 用循环把 preinit 和 init 两张表里的函数挨个调用一遍。" />

您平常在 Ubuntu 上写程序，运行库的启动代码通常会在进 `main` 以前替您做这件事。咱们写的内核可没有链接 newlib。OpenSBI 固件把控制权交到 `_start` 的时候，处理器已经进了主管态（S 模式），固件也没替咱们调过 C++ 的构造函数。

那咱们自己调过吗？请您回头看看[上一回写的 `boot.S`](./05-zero-bss.md)。咱们关了中断，给栈指针赋了初值，接着就从 `bss_begin` 开始给变量和对齐用的填充清零。到了 `bss_end` 咱们就停手了。后面留给栈的 64 KiB 虽然也在 `.bss` 输出节里，咱们可没给它清零。

您看看清零循环后面紧跟着什么？咱们直接 `call KernelMain` 了。就算咱们把表留在内核里，也没有 newlib 里那样的循环去调用表里的函数。按这回 Clang 给两个变量安排的位置，咱们清零以后两处的内容就都是 0 了，刚才反汇编出来的两条 `sd` 根本没机会执行。

笔者倒是可以仿照 newlib 的做法，在链接脚本里给表的两端取名 `__init_array_start` 和 `__init_array_end`。这样咱们在 `boot.S` 里也能写个循环，赶在 `KernelMain` 之前把表里的函数挨个调完。可是以后您在别处定义一个全局对象，开机时就可能多跑一段咱们在 `boot.S` 里看不见的代码。万一这段代码出了错，咱们连往串口打一个字的本事都还没有。

所以笔者选了另一个办法。能在编译期确定的初值，咱们就让编译器备好。非得等到运行时才能做的事，咱们在 `KernelMain` 里明明白白地写出来。至于哪个目标文件又往 `.init_array` 里放了东西，就交给链接脚本里的 `ASSERT` 去查。

::: warning 两边只改一边，构造函数就真没人调了
要是您只删掉了 `ASSERT`，链接器就不再检查 `.init_array` 的大小了。可是咱们在 `boot.S` 里没添一条指令，谁来调用表里的函数？哪天您要让内核支持全局对象的动态初始化，记下表的两端和补上调用循环的工作都得做，做完了再放开检查。
:::

## 传进去的明明是常量，怎么还要执行构造函数？

您看 `BootValue boot_value{42};`，明明花括号里写的就是常量。可咱们要给 `boot_value` 求初值，除了知道 `n` 是多少，还得知道构造函数拿这个 `n` 做了什么。能不能请编译器就在这一行检查一下？

从 C++20 起咱们就可以用 `constinit` 提出这个要求了。要看懂它检查的是什么，笔者想请您把 `witness` 和 `boot_value` 放到一块儿看。它们都是有静态存储期的全局变量，咱们从内核启动到关机都要给它们留着地方。

咱们给 `witness` 连个初值都没写，清成 0 就算给这个整数准备好初值了。那 `boot_value` 呢？咱们要是也停在这里，成员 `value` 里的 42 从哪儿来呢？您回头看看刚才的两条 `sd`，咱们还得让构造函数把 42 写进 `value`，然后才有给 `witness` 的那次赋值。

按 C++23 的规定，要是咱们没法给有静态存储期的变量做常量初始化，就得像刚才那样从零初始化开始了。咱们把零初始化和常量初始化合称为静态初始化，余下的初始化才叫动态初始化。您在反汇编里看到的两次写入就发生在 `boot_value` 的动态初始化期间。<RefLink :id="3" preview="静态初始化先于动态初始化，零初始化和常量初始化都属于静态初始化。" />

这里有个很容易弄反的地方。上回咱们明明让处理器跑了一个循环才把 `witness` 清成了 0，怎么还叫静态初始化呀？因为 C++ 规定的是 `witness` 在这个阶段该有什么值。至于装载程序搬了哪些字节，启动代码又清空了哪一段内存，那是咱们实现这个内核时做的选择。您可不能靠数指令来给初始化分类。

咱们在变量的定义上写了 `constinit`，编译器就得检查它有没有动态初始化了。只要有动态初始化的部分，哪怕编译器能提前算出最后的结果，咱们的写法也不合要求。<RefLink :id="4" preview="constinit 要求静态初始化，本身不要求变量只读。" /> 还有一处跟您熟悉的 `constexpr` 不一样。用 `constinit` 定义的变量不一定是只读的，往后咱们照样能改 `boot_value.value`。

### 把报错的位置从链接脚本挪到第 12 行

现在咱们还在 `~/cppos-lab/lab/static-init` 里。请您敲 `nano boot/kernel.cpp`，只在开头那个例子的第 12 行加一次 `constinit`。为了方便您对着行号看，笔者把改完的文件整个贴在这里：

```cpp
#include <stdint.h>

volatile uint64_t witness;

struct BootValue {
    uint64_t value;
    BootValue(uint64_t n) : value(n) {
        witness = value;
    }
};

constinit BootValue boot_value{42};

extern "C" void KernelMain() {
    (void)witness;
}
```

您保存退出以后再敲 `cmake --build build`，这回还没等到链接就报错了。笔者省去了文件名前面的目录：

```text
boot/kernel.cpp:12:21: error: variable does not have a constant initializer
   12 | constinit BootValue boot_value{42};
      |                     ^~~~~~~~~~~~~~
```

您往下找写着 `non-constexpr constructor` 的提示，再看 Clang 标出的声明位置，正是咱们在第 7 行写的构造函数。咱们没把它声明成 `constexpr`，所以常量求值时不能调用它。笔者试着只删掉了 `witness = value;`，留下一个空的函数体，编译器报的还是同一个错。

那要是咱们保留赋值，光给构造函数补上 `constexpr` 呢？笔者又试了一回，Clang 这回指到了第 8 行的等号。常量求值时可不能往全局的 `volatile` 变量 `witness` 里写东西。等笔者去掉了赋值，只留下 `constexpr` 构造函数里的 `value(n)`，编译就通过了。您看咱们完全可以写构造函数，得看用它初始化这个对象的时候能不能做常量求值。

### 让 KernelMain 决定什么时候写入 witness

不过咱们当初还想看到 `witness` 变成 42。笔者打算把赋值挪到一个普通的成员函数里。无论您刚才试到了哪一步，现在都请您敲 `nano boot/kernel.cpp`，用下面的内容替换整个文件。这回 `constinit` 已经写在里面了。您按 `Ctrl+O` 再按回车保存了文件，按 `Ctrl+X` 就退出来了。

```cpp
#include <stdint.h>

volatile uint64_t witness;

struct BootValue {
    uint64_t value;
    void apply() const { witness = value; }
};

constinit BootValue boot_value{42};

extern "C" void KernelMain() {
    boot_value.apply();
}
```

请您把上下两处 `boot_value{42}` 对着读。咱们连花括号都没动，42 却不再是传给 `n` 的实参了。改过的 `BootValue` 没有用户声明的构造函数，按 C++23 的规则它是个聚合类型。咱们在这里做的是聚合初始化，花括号里的 42 直接拿来初始化第一个成员 `value`，整个 `boot_value` 的初值也就能在编译期确定了。

咱们把原来写 `witness` 的那句赋值挪进了成员函数 `apply()`。您看函数名后面的 `const`，它限制的是通过这个函数修改对象自己的成员。读出 `value` 再写到对象外面的 `witness` 当然没问题。可要是咱们忘了在 `KernelMain` 里写 `boot_value.apply();`，谁也不会替咱们调用 `apply()`。

请您敲 `cmake --build build`，这回就能链接了。还有个对照实验挺有意思的。咱们只去掉 `constinit` 这个词，保留 `apply()` 和调用它的 `KernelMain`，您猜再敲一次 `cmake --build build` 会怎么样？笔者这里照样链接成功了，用 `llvm-readelf -lW build/kernel.elf` 看到的可读写段也和下面一样。原来咱们拿掉的只是检查，`boot_value` 的初值仍然满足常量初始化的要求。

不过以后您要是把初值换成运行时才能读到的数，写了 `constinit` 的地方马上就会报编译错误。至于别的源文件里有没有人忘了写 `constinit`，咱们可不能指望编译器在这里替咱们查。等链接器把各个目标文件的 `.init_array` 收到一起，咱们还有 `ASSERT` 检查表里有没有内容。

等您做完了对照实验，咱们用 nano 把定义恢复成 `constinit BootValue boot_value{42};`，其余各行仍用上面带 `apply()` 的写法。这里可用不着咱们备份的 `before.cpp`，里面存的还是上一回的代码。

## 42 是怎么进文件的

刚才占了 8 个字节的 `.init_array` 还在吗？咱们把恢复了 `constinit` 的内核重新构建一遍。您要是在初始化表里找不到函数了，再去 `.data` 里找找给 `boot_value` 准备的那个 42。

```bash
cmake --build build
llvm-readelf -SW build/kernel.elf
llvm-readelf -lW build/kernel.elf
llvm-objdump -s -j .data build/kernel.elf
llvm-nm -nC build/kernel.elf
llvm-objdump -d build/kernel.elf
```

`-SW` 列的是节，您在节的列表里找 `.init_array`，这回一个也找不着了，跟它做伴的 `.rela.init_array` 也一起没了。再看 `-lW` 列出的程序头，那个可读、可写的段，笔者读到的数字是这样的。

```text
  LOAD           0x002000 0x0000000080400000 0x0000000080400000 0x000008 0x011010 RW  0x1000
```

[上回咱们看程序头的时候](./05-zero-bss.md)，可读写段的 `FileSiz` 还是 0。现在您再看同一栏，`FileSiz` 变成了 `0x8`。文件里多出来的 8 个字节，正是 `boot_value` 的成员 `value`。负责装载的程序把内核读进内存时，把这 8 个字节也放到了 `0x80400000`。咱们再看 `MemSiz` 比文件多出来的那一截，里面有给栈留了地方的 `.bss`，外加把 `.bss` 顶到页边界的一段空当。

这 8 个字节里装的是什么，咱们把它自己倒出来看。`-s` 按十六进制列出节的内容，`-j .data` 让它只列出 `.data` 的内容。

```text
Contents of section .data:
 80400000 2a000000 00000000                    *.......
```

头一个字节 `2a` 您该眼熟，换算出来的就是 42。咱们编出来的 RV64 内核文件用的是小端序，数的低位放在前面，所以 42 后面跟着七个 0，ASCII 栏里的星号也是它。这个 42 从您写进源码起就没变过，构建和链接的末尾才住进 `kernel.elf` 里，跟着内核一路走到了装载，中间咱们谁也没碰过它。

符号表也是咱们的老朋友了，`-n` 按地址排序，`-C` 把修饰过的 C++ 名字还原。笔者从输出里摘了相邻的几行。

```text
0000000080400000 D boot_value
0000000080400000 A kKernelData
0000000080401000 B bss_begin
0000000080401000 B witness
```

您看 `boot_value` 和 `kKernelData` 的数值一模一样，怎么中间的字母一个是 `D` 一个是 `A`？咱们这里的大写字母表示全局符号，字母本身还告诉咱们符号的种类。`D` 说的是有初值的数据，`A` 说的是绝对符号，后续链接也不再改变它的值。再往下的 `B` 才是咱们清过的 `.bss`，`witness` 正好就在它的开头。<RefLink :id="5" preview="nm 如何用符号类型区分绝对符号、初始化数据和 BSS 中的符号。" />

最后请您看 `KernelMain` 本身变成了什么样。

```text
000000008020003a <KernelMain>:
8020003a: 00200517     	auipc	a0, 0x200
8020003e: fc650513     	addi	a0, a0, -0x3a
80200042: 6108         	ld	a0, 0x0(a0)
80200044: 00201597     	auipc	a1, 0x201
80200048: faa5be23     	sd	a0, -0x44(a1)
8020004c: 8082         	ret
```

您找得到调用 `apply` 的指令吗？Clang 已经把它的函数体并进了 `KernelMain`。头两条指令咱们已经见过好几回了，`auipc` 加上 `addi` 就凑出了 `0x80400000`，正是 `boot_value` 的地址。`ld` 从那儿把 42 读进了寄存器 `a0`。接下来的 `auipc` 和 `sd` 用到的地址是 `0x80401000`，咱们刚在符号表里找到过它，`sd` 就把 `a0` 里的数写进了 `witness`。上回咱们从 `witness` 读了一次，这回反过来往里面写了。

## 在 GDB 里看 witness 从 0 变到 42

文件和指令都对上了，最后咱们让处理器真跑一遍。还是熟悉的两个窗口，第一个窗口里启动等着调试器的 QEMU，咱们让它在本地的 1234 端口等着。

```bash
cd ~/cppos-lab/lab/static-init
cmake --build build --target debug
```

第二个窗口也请您打开同一个目录里刚生成的 ELF 文件。

```bash
cd ~/cppos-lab/lab/static-init
gdb-multiarch -q build/kernel.elf
```

等您见到了 `(gdb)` 提示符，咱们就连上去，把临时断点设在 `KernelMain` 的入口地址上。

```text
target remote 127.0.0.1:1234
tbreak *KernelMain
continue
p boot_value
p witness
```

咱们明明把断点设在了 `KernelMain` 的入口，怎么您敲完 `continue`，GDB 显示的却是 `BootValue::apply`，还把源码的第 7 行列出来了？

```text
7	    void apply() const { witness = value; }
$1 = {value = 42}
$2 = 0
```

断点确实停在咱们要找的 `KernelMain` 入口。刚才咱们看反汇编的时候，已经知道 `apply` 的函数体给并进来了。GDB 照着调试信息把这一段指令显示成了 `BootValue::apply`，这就是您在调试器里看到的内联函数。<RefLink :id="6" preview="GDB 对内联函数照常显示函数名、参数和局部变量。" />

请您对着 `$1` 和 `$2` 看。`boot_value` 的成员已经是 42，QEMU 装载内核时就把文件里的 8 个字节搬进来了。`witness` 倒是还跟上回一样，咱们在 `.bss` 清零循环里给它写了 0，刚才看到的 `sd` 还没执行。

咱们把下一个断点设在返回的路上。停在入口的时候，`call KernelMain` 展开的两条指令都已经走完了，寄存器 `ra` 里装着的正是返回地址，敲 `tbreak *$ra` 就把临时断点立在那儿了。

```text
tbreak *$ra
continue
p witness
```

咱们这回停在了 `boot.S` 第 17 行，就是 `call` 之后的 `wfi`。

```text
17	3:  wfi
$3 = 42
```

`witness` 从 0 变到了 42。这一回的写入是谁做的，咱们看得清清楚楚，`KernelMain` 一进门就执行了并进来的 `apply`，把 42 从 `.data` 搬到了 `.bss`。

### 结束调试，把两边归置好

请您照旧输入 `kill`，等它来问的时候输入 `y` 确认，再敲 `quit` 就退出调试器了。第一个窗口里会出现调试器结束 QEMU 的消息，笔者这里贴的是原文。

```text
qemu-system-riscv64: QEMU: Terminated via GDBstub
```

还有一步请您务必做完。咱们一直在 `~/cppos-lab/lab/static-init` 里做实验，手写工程 `~/cppos-lab/mine` 里的 `kernel.cpp` 还是上一回的样子。请您把刚才调试过的 `boot/kernel.cpp` 复制回 `mine`，咱们回到手写工程里重新构建。实验目录里的 `before.cpp` 是改动前的备份，只有您想退回上一回的写法时才用它替换 `boot/kernel.cpp` 并重新构建。

```bash
cp ~/cppos-lab/lab/static-init/boot/kernel.cpp ~/cppos-lab/mine/boot/kernel.cpp
cd ~/cppos-lab/mine
cmake --build build
```

现在您想知道 `witness` 到底变没变成 42，还得打开两个窗口才能在 GDB 里看到它的值。[下一篇咱们给内核添上往串口打印字符的本事](./07-console.md)，让它自己跟您打个招呼。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: Sections" url="https://gabi.xinuos.com/elf/03-sheader.html" />
  <ReferenceItem :id="2" author="Newlib" title="newlib/libc/misc/init.c: __libc_init_array" url="https://sourceware.org/cgit/newlib-cygwin/tree/newlib/libc/misc/init.c" />
  <ReferenceItem :id="3" author="cppreference" title="Initialization" url="https://en.cppreference.com/w/cpp/language/initialization.html" />
  <ReferenceItem :id="4" author="cppreference" title="constinit specifier (since C++20)" url="https://en.cppreference.com/w/cpp/language/constinit.html" />
  <ReferenceItem :id="5" author="GNU Binutils" title="nm" url="https://sourceware.org/binutils/docs/binutils/nm.html" />
  <ReferenceItem :id="6" author="GNU GDB" title="Debugging with GDB: Inline Functions" url="https://sourceware.org/gdb/current/onlinedocs/gdb.html/Inline-Functions.html" />
</ReferenceCard>

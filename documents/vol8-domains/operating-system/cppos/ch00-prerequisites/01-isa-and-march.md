---
title: "rv64imac_zicsr_zifencei，这一串字母选了哪些指令？"
description: "把第一站编译命令里 -march 的每个字母对到一类指令，对着 OpenSBI 横幅看咱们少选了什么、为什么敢少，再用同一个加法函数看 ret 怎么从 4 字节缩成 2 字节，最后试一次 medlow 为什么链不到 0x80200000。"
chapter: 0
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# rv64imac_zicsr_zifencei，这一串字母选了哪些指令？

第一站给 RISC-V 编译一个加法函数时，咱们的命令里有这么一长串：`--target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64`。笔者当时说，`c` 允许用 16 位的压缩指令，别的事第四站再说。现在呢，我们就要准备进行精彩的RISC-V的生活。因为我认为，进行RISC-V的生活是需要一个大前提：你要了解RISC-V，要不然的话就是看着指令天书：Man，what can i say!

## 让我们先来了解一下指令集吧

处理器能执行哪些指令、这些指令怎么用 0 和 1 表示，由它的指令集来规定。所以下一次，当你遇见一个新的架构（嗯，不管是哪位大佬整的好活），你都可以问问：哪里有你的架构的指令集手册呢？这决定了我们如何操作您的CPU。

您平时听说的 x86-64、ARM，说的都是指令集。RISC-V 也是其中一种，它的特点是把指令拆成了一份菜单：有一道基础的，其余的都是可选的扩展，每样扩展用一个字母或者一个 `Z` 开头的缩写来点单。咱们编译选项里的 `-march`，就是在替编译器点单，告诉它这位客人吃得下哪些菜。

基础的那道叫 `I`，是 64 位 RISC-V 的基础整数指令集，加减、读写内存、跳转、比较，都在里面。再往上就按需点：`M` 是乘除法，`A` 是原子操作，`F` 和 `D` 是单精度和双精度浮点，`C` 是 16 位的压缩指令，`H` 是给虚拟化用的。规范里还有个 `G`，它是 `IMAFD` 外加 `Zicsr` 和 `Zifencei` 的合称，点一个 `G` 等于点了这一桌。<RefLink :id="5" preview="RISC-V 的扩展命名约定，G 是哪几样的合称。" />

那 `Zicsr` 和 `Zifencei` 又是什么？它们是两个以 `Z` 开头的小扩展。`Zicsr` 是读写控制与状态寄存器的那几条指令，第四站一开头就会用到。`Zifencei` 只有一条 `fence.i`，作用是让处理器重新读取刚写进内存的指令代码，第四站装载用户程序时咱们会碰到它。<RefLink :id="3" preview="Zicsr 扩展定义的 CSR 读写指令。" /> <RefLink :id="4" preview="Zifencei 扩展定义的 fence.i 指令。" /> 这两样以前是算在 `I` 里的，规范后来把它们拆出来单独命名，新一点的工具链就要求您在 `-march` 里写明白，所以咱们的选项后面才拖着这一截。

Clang 自己就能把这份菜单列出来。请您在终端里敲一下，输出很长，笔者只摘了咱们用得着的前几行。

```bash
clang --target=riscv64-unknown-elf --print-supported-extensions
```

```text
All available -march extensions for RISC-V

    Name                 Version   Description
    i                    2.1       'I' (Base Integer Instruction Set)
    e                    2.0       'E' (Embedded Instruction Set with 16 GPRs)
    m                    2.0       'M' (Integer Multiplication and Division)
    a                    2.1       'A' (Atomic Instructions)
    f                    2.2       'F' (Single-Precision Floating-Point)
    d                    2.2       'D' (Double-Precision Floating-Point)
    c                    2.0       'C' (Compressed Instructions)
    h                    1.0       'H' (Hypervisor)
    zicsr                2.0       'Zicsr' (CSRs)
    zifencei             2.0       'Zifencei' (fence.i)
```

您看，`rv64imac_zicsr_zifencei` 里一共点了五样：基础的 `I`，乘除的 `M`，原子的 `A`，压缩的 `C`，再加上两个 `Z` 开头的小扩展。

## 这台机器会的比咱们点的多

请您回到[项目导读](../index.md)里那段 OpenSBI 的横幅，往下找 `Boot HART` 开头的几行。

```text
Boot HART Base ISA          : rv64imafdch
Boot HART ISA Extensions    : sstc,zicntr,zihpm,zicboz,zicbom,sdtrig,svadu
```

QEMU 模拟出来的这颗处理器，基础指令集报的是 `rv64imafdch`，比咱们点的多了浮点的 `F`、`D` 和虚拟化的 `H`，后面那一行还有一堆扩展。欸别怕，想想看，虚拟机的指令支持的，比我们的交叉编译器还要更多的话，是不是也不耽误我们运行啊！是的。

那咱们为什么不多点一点？浮点对咱们这个小内核没什么用，内核里算的都是页号、进程编号这种整数。而且第四站保存陷入时的寄存器，咱们只保存 32 个整数寄存器。要是编译器用上了浮点寄存器，那几十个寄存器也得跟着保存和恢复，不然用户程序的浮点数就会被内核冲掉。干脆不让它用。

> 这一点，Cinux处理这些内容曾经都快哭了，没有处理好，程序就会出现各种问题！

::: warning
请您别顺手把 `-march` 改成 `rv64gc`。那样编译器就可以用浮点寄存器传参和存局部变量，第四站排 `Context` 结构时却没有给浮点寄存器留位置。咱们点菜点得少，是为了让后面保存寄存器的活儿少一半。
:::

## 同一个加法，ret 怎么从 4 字节缩成了 2 字节

`-mabi=lp64` 管的是另一件事。它约定 `long` 和指针都占 64 位，整数和指针一律走整数寄存器，不用浮点寄存器传参。要是写成 `lp64d`，`double` 类型的参数就可以走浮点寄存器了，咱们用不着。

光说不练没意思。请您在 `~/cppos-lab/lab` 下面新建一个目录，把第一站那个加法函数原样放进去。

```bash
mkdir -p ~/cppos-lab/lab/prereq-01
cd ~/cppos-lab/lab/prereq-01
```

```cpp
extern "C" unsigned long add(unsigned long left, unsigned long right) {
    return left + right;
}
```

咱们先用最朴素的 `rv64i` 编一遍，只给它基础指令集，再看反汇编。

```bash
clang++ --target=riscv64-unknown-elf -march=rv64i -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o add-rv64i.o
llvm-objdump -d add-rv64i.o
```

```text
0000000000000000 <add>:
       0: 00a58533     	add	a0, a1, a0
       4: 00008067     	ret
```

请您看地址那一列。第一条指令在 `0`，第二条在 `4`，中间隔了 4 个字节。机器码那一列也是满满的 8 个十六进制数字，一个十六进制数字 4 位，8 个正好 32 位。

再把 `C` 和那两个小扩展加上，这就是咱们后面每一站都要用的写法。

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o add-rv64imac.o
llvm-objdump -d add-rv64imac.o
```

```text
0000000000000000 <add>:
       0: 952e         	add	a0, a0, a1
       2: 8082         	ret
```

这回两条指令各占 2 个字节，机器码只剩 4 个十六进制数字。汇编还是那两句，一个字没变，变的是它们的长度。`C` 扩展给常用的指令另配了一套 16 位的短编码，同样的 `ret`，短编码是 `8082`，长编码是 `00008067`。<RefLink :id="2" preview="C 扩展用 16 位编码表示常用的整数指令。" /> 顺便说一句，加法的两个操作数换了位置，长版本写的是 `a1` 加 `a0`，短版本写的是 `a0` 加 `a1`。压缩版的加法要求第一个源操作数必须和目标是同一个寄存器，编译器就把它调换了一下，反正加法交换律嘛。

您要是不信，把 `-march` 换成 `rv64gc` 再编一遍，这个函数的反汇编和刚才一模一样，因为浮点指令它一条都没用上。差异要到用了浮点数的程序上才看得出来。

## 地址从哪儿来：medlow 和 medany

编译选项里还有一项 `-mcmodel=medany`，第一站笔者说它管的是怎么找地址，现在咱们把这句话说清楚。RISC-V 的指令里塞不下一个完整的 64 位地址，想引用一个变量，得先拼出一个地址再访问。拼法有好几种，叫代码模型。<RefLink :id="6" preview="medlow 只能寻址低 2 GiB 和高 2 GiB，medany 能寻址前后各 2 GiB。" />

`medlow` 的拼法是拿 `lui` 把地址的高 20 位装进寄存器，再用低 12 位补齐。地址得整个写在指令里，所以它只能访问从 0 算起的低 2 GiB 和紧挨着顶端的高 2 GiB。`medany` 的拼法是拿 `auipc` 算出当前指令地址加上一个偏移，只要目标离当前指令不超过前后 2 GiB，地址本身在哪儿都行。

咱们写一个读全局变量的函数，两种模型各编一遍，`-dr` 让反汇编把重定位也列出来。

```cpp
unsigned long witness = 42;

extern "C" unsigned long read_witness() {
    return witness;
}
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medlow -c global.cpp -o g-medlow.o
llvm-objdump -dr g-medlow.o
```

```text
0000000000000000 <read_witness>:
       0: 00000537     	lui	a0, 0x0
			0000000000000000:  R_RISCV_HI20	witness
       4: 00053503     	ld	a0, 0x0(a0)
			0000000000000004:  R_RISCV_LO12_I	witness
       8: 8082         	ret
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medany -c global.cpp -o g-medany.o
llvm-objdump -dr g-medany.o
```

```text
0000000000000000 <read_witness>:
       0: 00000517     	auipc	a0, 0x0
			0000000000000000:  R_RISCV_PCREL_HI20	witness
       4: 00053503     	ld	a0, 0x0(a0)
			0000000000000004:  R_RISCV_PCREL_LO12_I	.Lpcrel_hi0
       8: 8082         	ret
```

两段代码只差第一条指令和重定位的名字。`medlow` 那段要的是 `witness` 这个地址的高 20 位，`medany` 那段要的是从当前指令到 `witness` 的距离的高 20 位。目标文件里两个数都还是 0，链接的时候才知道填多少。

咱们的内核链接在 `0x80200000`，早就出了低 2 GiB 的范围。您要是不服，可以回到 `~/cppos-lab/reference13`，把 `cmake/rv64.cmake` 里的 `medany` 改成 `medlow`，另开一个构建目录链一次。

```text
ld.lld: error: ...:(function Pages::self() ...): relocation R_RISCV_HI20 out of range: 525312 is not in [-524288, 524287]; references 'Pages::self()::g_pages'
```

链接器算出 `g_pages` 的高 20 位是 525312，超出了 `lui` 能装的上下 524288。请您把那行改回 `medany`，删掉那个构建目录。

## 还有两项小开关

`-mno-relax` 关的是链接器的松弛。您看刚才反汇编里的重定位，笔者为了省地方没抄全，每条重定位后面其实还跟着一条 `R_RISCV_RELAX`。它是在告诉链接器，这里允许改写：要是链接完发现 `auipc` 加 `addi` 能换成更短的一串，就换掉。<RefLink :id="7" preview="链接松弛可以把 auipc 加 addi 的组合改写成更短的形式。" /> 对普通程序是好事，可咱们后面要拿手写的汇编和反汇编一行一行对着看，链接器悄悄改了写法就对不上了，所以关掉。

`-msmall-data-limit=0` 管的是小变量放哪儿。默认情况下，几个字节的小变量会被归到 `.sdata` 这样的小数据区，那是给 `gp` 寄存器相对寻址准备的。咱们第一站的启动代码没有给 `gp` 赋值，干脆不让编译器往那儿放。您把刚才的 `global.cpp` 用 `-msmall-data-limit=8` 和 `=0` 各编一遍，再看看节名。

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medany -msmall-data-limit=8 -c global.cpp -o g-sd8.o
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medany -msmall-data-limit=0 -c global.cpp -o g-sd0.o
llvm-readelf -S g-sd8.o | grep -E "sdata|\.data"
llvm-readelf -S g-sd0.o | grep -E "sdata|\.data"
```

```text
  [ 4] .sdata            PROGBITS        0000000000000000 000050 000008 00  WA  0   0  8
  [ 4] .data             PROGBITS        0000000000000000 000050 000008 00  WA  0   0  8
```

`witness` 从 `.sdata` 搬到了普通的 `.data`，别的没变。第二站的页池是全局的，到时候咱们看 `llvm-nm` 的输出，它就会在 `.bss` 里，不会跑到什么以 `s` 开头的节里去。

现在这一串选项您都认得了。可反汇编里那个 `a0`，还有 `sp`、`t0` 这些名字，又是哪儿来的？[下一篇咱们把 32 个整数寄存器数一遍](./02-registers.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="RV64I Base Integer Instruction Set, Version 2.1" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="C Extension for Compressed Instructions, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/c-st-ext.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Zifencei Extension for Instruction-Fetch Fence, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zifencei.html" />
  <ReferenceItem :id="5" author="RISC-V International" title="ISA Extension Naming Conventions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/naming.html" />
  <ReferenceItem :id="6" author="RISC-V psABI" title="Code Models: medlow and medany" url="https://docs.riscv.org/reference/abi/v1.0/riscv-elf-code-models.html" />
  <ReferenceItem :id="7" author="RISC-V psABI" title="Linker Relaxation" url="https://docs.riscv.org/reference/abi/v1.0/riscv-elf-linker-relaxation.html" />
</ReferenceCard>

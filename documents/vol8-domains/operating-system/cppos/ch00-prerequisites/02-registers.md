---
title: "a0 和 x10 是同一个寄存器吗？32 个整数寄存器各管什么"
description: "RISC-V 有 32 个整数寄存器，编号 x0 到 x31，每条指令只能编下 5 位寄存器编号，可反汇编和 GDB 用的是 a0、sp、t0 这些别名。这篇给出对照表，分清哪些寄存器调函数时会被冲掉，再看一个有 9 个参数的函数，第 9 个参数是怎么被放到栈上的。"
chapter: 0
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# a0 和 x10 是同一个寄存器吗？32 个整数寄存器各管什么

上一篇的反汇编里，加法把结果放进了 `a0`，`ret` 从 `ra` 找回家的路。这些两个字母的名字是哪儿来的？它们和 `x0`、`x10` 这种编号又是什么关系？

好吧不自问自答了。这里就直接梭哈开干。

## 一套编号，一套别名

RISC-V 的整数寄存器有 32 个，编号从 `x0` 到 `x31`。编号 5 位就够表示了（这里友情提示一下，2的5次方就是32），所以指令里留给寄存器的字段都是 5 位，这也是指令能压到 32 位的原因之一。`x0` 很特别，从它读出来永远是 0，往里写什么都没用。

编号好编，不好记。写程序的人给它们另起了一套别名，编译器、反汇编器和 GDB 都用别名。两套名字指的都是同一个寄存器，`a0` 就是 `x10`，`sp` 就是 `x2`。别名按用途分成几组，下面这张表是 psABI 里定的，<RefLink :id="1" preview="整数寄存器的编号、ABI 别名和是否跨调用保存的对照表。" /> 最后一列咱们马上就讲。

| 编号       | 别名      | 用途                 | 调用别的函数后还在吗 |
| ---------- | --------- | -------------------- | -------------------- |
| x0         | zero      | 恒为零               | 不用保存             |
| x1         | ra        | 返回地址             | 不在                 |
| x2         | sp        | 栈指针               | 在                   |
| x3         | gp        | 全局指针             | 程序不该动它         |
| x4         | tp        | 线程指针             | 程序不该动它         |
| x5 到 x7   | t0 到 t2  | 临时寄存器           | 不在                 |
| x8 到 x9   | s0 到 s1  | 要跨调用保存的寄存器 | 在                   |
| x10 到 x17 | a0 到 a7  | 参数和返回值         | 不在                 |
| x18 到 x27 | s2 到 s11 | 要跨调用保存的寄存器 | 在                   |
| x28 到 x31 | t3 到 t6  | 临时寄存器           | 不在                 |

咱们把 GDB 请出来亲眼看一遍。请您在第一个终端窗口里启动第 13 站那份内核，让它停下来等调试器。

```bash
cd ~/cppos-lab/reference13
cmake --build build --target debug
```

再开第二个终端窗口，用 GDB 打开同一份内核文件。

```bash
cd ~/cppos-lab/reference13
gdb -q build/kernel.elf
```

等 `(gdb)` 提示符出来了，咱们把临时断点下在内核的入口 `_start`，再接着运行。OpenSBI 把执行权交给咱们的那一刻，处理器就会停下来。

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
info registers
```

欸别着急，我慢慢说：这上面四行话是你依次输入的，分别的意思是：大哥连接到127.0.0.1:1234上，大哥你执行到一个叫做_start的时候停下里，把内核挂起来，然后继续跑，然后打印一下registers的内容。GDB当然在您使用LLM许愿之后，很有可能不咋用了——但是我们仍然推介您学习一下，了解一下调试器这个东西`=w=`。

笔者这边 `info registers` 列出来的前几行是这样的，寄存器里的数是 OpenSBI 留下的，您的不一样也不要紧，咱们只看名字。顺便说一句 `a1` 里那个 `0x87e00000`，是固件交给咱们的设备树在内存里的地址，cppos 不读它，知道有这么回事就行。

```text
ra             0x80005b52	0x80005b52
sp             0x80045e30	0x80045e30
gp             0x0	0x0
tp             0x80046000	0x80046000
t0             0x10	16
t1             0x0	0
t2             0x0	0
fp             0x80045e70	0x80045e70
s1             0x80200000	2149580800
a0             0x0	0
a1             0x87e00000	2279604224
a2             0x0	0
a3             0x1	1
```

您数一数，`ra`、`sp`、`gp`、`tp` 是 4 个，`t0` 到 `t2` 是 3 个，然后是 `s1`，再往后是 `a0` 到 `a7`。怎么少了一个？表里 `x8` 的别名是 `s0`，GDB 却把它印成了 `fp`，意思是帧指针。psABI 允许编译器拿 `x8` 当帧指针用，GDB 就按这个用途叫它了。您往后翻 `trap.S`，里面写的还是 `s0`，两个名字指的还是同一个寄存器。

`gp` 和 `tp` 两个咱们这个内核用不着。上一篇说过，编译选项已经让小变量不靠 `gp` 寻址了。第四站排寄存器的时候，咱们照样给它们留了位置，保存的时候原样存进去、原样取回来，不用管里面是什么。

## 哪些寄存器得保住

最后一列说的是这么一回事。您在 C++ 里写 `outer` 调用 `helper`，`outer` 里有一个局部变量在 `helper` 返回以后还要用。编译器可以把它放在一个寄存器里，可 `helper` 也在用寄存器，万一它把同一个寄存器改了呢？

psABI 的办法是把寄存器分成两类。`t` 开头的临时寄存器和 `a` 开头的参数寄存器，谁都可以改，调用别的函数以后就别指望它们还是原来的值。`s` 开头的寄存器，谁想用谁负责，用完必须恢复原样再返回。这样一来，`outer` 要跨调用保留的东西就放进 `s` 寄存器，`helper` 想用 `s0` 就得先把它存到栈上，返回前再取回来。每次调用最多保存自己动过的几个 `s` 寄存器，不用把 32 个全存一遍。

咱们编一个看看。`outer` 先把 `n` 的三倍算出来，调用 `helper`，再把两边的数加起来。请您把下面的代码存成 `keep.cpp`，`helper` 只有声明没有定义，链接以前它不会碍事。

```cpp
extern "C" unsigned long helper(unsigned long n);

extern "C" unsigned long outer(unsigned long n) {
    unsigned long keep = n * 3;
    unsigned long result = helper(n);
    return keep + result;
}
```

```bash
mkdir -p ~/cppos-lab/lab/prereq-02
cd ~/cppos-lab/lab/prereq-02
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c keep.cpp -o keep.o
llvm-objdump -d keep.o
```

```text
0000000000000000 <outer>:
       0: 1141         	addi	sp, sp, -0x10
       2: e406         	sd	ra, 0x8(sp)
       4: e022         	sd	s0, 0x0(sp)
       6: 00151593     	slli	a1, a0, 0x1
       a: 00a58433     	add	s0, a1, a0
       e: 00000097     	auipc	ra, 0x0
      12: 000080e7     	jalr	ra <outer+0xe>
      16: 9522         	add	a0, a0, s0
      18: 60a2         	ld	ra, 0x8(sp)
      1a: 6402         	ld	s0, 0x0(sp)
      1c: 0141         	addi	sp, sp, 0x10
      1e: 8082         	ret
```

您看函数开头那三条。`sp` 先减 16，腾出一块栈空间，`ra` 和 `s0` 各占 8 字节存进去。`ra` 是自己返回的地址，调 `helper` 要用 `ra` 存 `helper` 的返回地址，原来的就先收好。`s0` 是别人寄存在这儿的东西，咱们要用，也得先收好。

然后编译器把 `keep` 算进了 `s0`：`a1` 等于 `n` 加 `n`，再加一个 `n`，乘法被拆成了移位和加法。`helper` 的结果从 `a0` 回来，和 `s0` 一加就是返回值。末尾三条把 `ra` 和 `s0` 取回来，`sp` 加回 16，再 `ret`。`a1` 这些 `a` 和 `t` 寄存器，`outer` 一个都没存，它知道调用完 `helper` 以后这些都不作数了。

## 第九个参数去哪儿了

参数寄存器只有 `a0` 到 `a7` 八个。前八个参数从左到右依次放进去，返回值放回 `a0`。要返回的东西装满了两个机器字，比如第四站那个只有 `cause` 和 `value` 两个成员的 `Trap`，就用 `a0` 和 `a1` 一起带回去。<RefLink :id="2" preview="整数参数依次放在 a0 到 a7，超过的放到栈上，返回值放在 a0。" /> 那第九个参数呢？放到栈上。

咱们写一个有九个参数的函数，它只把第九个参数原样返回。这次笔者把定义和调用分在两个文件里，不然编译器一眼看穿 `ninth` 的函数体，干脆把调用优化没了。定义存成 `ninth-def.cpp`，调用存成 `ninth-call.cpp`。

```cpp
extern "C" unsigned long ninth(unsigned long a, unsigned long b, unsigned long c, unsigned long d,
                                unsigned long e, unsigned long f, unsigned long g, unsigned long h,
                                unsigned long i) {
    return i;
}
```

```cpp
extern "C" unsigned long ninth(unsigned long a, unsigned long b, unsigned long c, unsigned long d,
                                unsigned long e, unsigned long f, unsigned long g, unsigned long h,
                                unsigned long i);

extern "C" unsigned long caller(unsigned long seed) {
    return ninth(seed, 2, 3, 4, 5, 6, 7, 8, seed + 8);
}
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c ninth-def.cpp -o ninth-def.o
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c ninth-call.cpp -o ninth-call.o
llvm-objdump -d ninth-call.o
llvm-objdump -d ninth-def.o
```

先看调用的一方。

```text
0000000000000000 <caller>:
       0: 1141         	addi	sp, sp, -0x10
       2: e406         	sd	ra, 0x8(sp)
       4: 00850293     	addi	t0, a0, 0x8
       8: 4589         	li	a1, 0x2
       a: 460d         	li	a2, 0x3
       c: 4691         	li	a3, 0x4
       e: 4715         	li	a4, 0x5
      10: 4799         	li	a5, 0x6
      12: 481d         	li	a6, 0x7
      14: 48a1         	li	a7, 0x8
      16: e016         	sd	t0, 0x0(sp)
      18: 00000097     	auipc	ra, 0x0
      1c: 000080e7     	jalr	ra <caller+0x18>
      20: 60a2         	ld	ra, 0x8(sp)
      22: 0141         	addi	sp, sp, 0x10
      24: 8082         	ret
```

第二个到第八个参数是常数，编译器用 `li` 直接装进 `a1` 到 `a7`。第九个参数 `seed + 8` 先算到 `t0` 里，再用 `sd t0, 0(sp)` 存到栈顶。`sp` 减的那 16 个字节，就是给它和 `ra` 腾的地方。等 `ninth` 一进来，`0(sp)` 指的就是这个位置。

```text
0000000000000000 <ninth>:
       0: 6502         	ld	a0, 0x0(sp)
       2: 8082         	ret
```

被调用的一方什么都没多做，一条 `ld a0, 0(sp)` 把第九个参数从栈顶取出来放进返回值的位置，就回去了。第四站咱们把用户栈上的参数摆好，让用户程序从 `a0` 里拿到它，走的就是同一套约定的另一个方向。

## 栈往低地址长，还得对齐

刚才您看到 `sp` 一进函数就减了一个数，这是 RISC-V 的约定，栈往低地址生长。第一站的启动代码把 `sp` 设成 `stack_top`，那是留给栈的那段内存的末尾再往后一个字节，第一次往栈里写东西之前，`sp` 先往下减，才落到栈的范围里。

减多少也有讲究。psABI 要求调用别的函数那一刻，`sp` 必须是 16 的整数倍。<RefLink :id="2" preview="栈指针在调用时必须按 16 字节对齐。" /> 所以 `outer` 只用了 16 字节，`caller` 也只用了 16 字节。咱们写一个用五个 64 位局部变量的函数看看。

```cpp
extern "C" __attribute__((noinline)) unsigned long sum(const unsigned long* words);

extern "C" unsigned long frame(unsigned long n) {
    unsigned long local[5] = {n, n + 1, n + 2, n + 3, n + 4};
    return sum(local);
}
```

`local` 的地址要传给 `sum`，编译器没法把它藏进寄存器，只能老老实实放在栈上。这段存成 `frame.cpp`。

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c frame.cpp -o frame.o
llvm-objdump -d frame.o
```

```text
0000000000000000 <frame>:
       0: 7179         	addi	sp, sp, -0x30
       2: f406         	sd	ra, 0x28(sp)
       4: 00150593     	addi	a1, a0, 0x1
       8: 00250613     	addi	a2, a0, 0x2
       c: 00350693     	addi	a3, a0, 0x3
      10: 00450713     	addi	a4, a0, 0x4
      14: e02a         	sd	a0, 0x0(sp)
      16: e42e         	sd	a1, 0x8(sp)
      18: e832         	sd	a2, 0x10(sp)
      1a: ec36         	sd	a3, 0x18(sp)
      1c: f03a         	sd	a4, 0x20(sp)
      1e: 850a         	mv	a0, sp
      20: 00000097     	auipc	ra, 0x0
      24: 000080e7     	jalr	ra <frame+0x20>
      28: 70a2         	ld	ra, 0x28(sp)
      2a: 6145         	addi	sp, sp, 0x30
      2c: 8082         	ret
```

五个变量占 `0(sp)` 到 `0x20(sp)`，一共 40 字节，`ra` 放在 `0x28(sp)`，是第 41 到 48 个字节。`sp` 减的 `0x30` 就是 48，正好是 16 的整数倍，中间空出来的 8 个字节什么都没放，就是对齐凑的数。`mv a0, sp` 把栈顶的地址当作指针传给 `sum`，局部变量在栈上是连着排的，`local[1]` 就在 `local[0]` 后面 8 个字节。

看完寄存器，再看反汇编就顺眼多了。可 `li`、`mv`、`j` 这些指令，您翻遍规范都找不到它们的编号，这是怎么回事？[下一篇咱们说清伪指令和反汇编的读法](./03-read-objdump.md)。

请您照旧在 GDB 里敲 `kill`，它来问的时候敲 `y`，再敲 `quit` 退出。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="RISC-V ABIs: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="RISC-V ABIs: Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
</ReferenceCard>

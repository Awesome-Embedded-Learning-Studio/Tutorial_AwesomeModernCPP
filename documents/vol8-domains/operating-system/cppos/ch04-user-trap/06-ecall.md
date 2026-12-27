---
title: "ecall 之后，内核怎么把 a0 里的 42 保存下来？"
description: "给 from_user 补上保存用户寄存器和恢复内核调用现场的汇编，拿一次取指缺页和正常环境调用作对照。"
chapter: 4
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

# ecall 之后，内核怎么把 a0 里的 42 保存下来？

咱们[上回停在了 from_user](./05-sret.md)。那一刻 `a0` 里明明还有用户写的 `42`，可惜咱们往下只走了一条指令，自己就用 `li a0, '!'` 把它盖掉了。

要是您把打叹号的代码换成 `ret`，这就能回到 `KernelMain` 了吗？处理器倒是已经回到了主管态，可 `ret` 找的是用户的 `ra`。咱们给用户准备的 `ra` 可是零呀。笔者想找的是调用 `RunUser` 时留在内核栈上的返回地址。

## 谁还记得内核栈在哪里？

请您在 Ubuntu 终端里打开这几回一直在改的文件。咱们只往 `from_user:` 和 `supervisor_fault:` 之间插代码。上面 `RunUser` 末尾的 `sret` 留着，下面打叹号的几行也留着。

```bash
cd ~/cppos-lab/mine
nano kernel/device/rv64/trap.S
```

咱们在 `from_user:` 正下方插入下面的汇编。您写完别急着退出编辑器，咱们还有一段要接进来。

```asm
    csrrw t6, sscratch, t6
    beqz t6, supervisor_fault
    user_registers sd
    csrr t0, sstatus
    andi t0, t0, SSTATUS_SPP
    bnez t0, supervisor_fault
    csrrw t0, sscratch, zero
    sd t0, CTX_T6(t6)
    csrr t0, sepc
    sd t0, CTX_PC(t6)
```

咱们这回碰到的麻烦，和上次装寄存器的时候正好反过来。要把用户的寄存器存进 `Context`，咱们得找个寄存器装它的地址。可是您随便挑一个来用，那个寄存器原来的值不就没了吗？

您看第一句 `csrrw`。中间写的是咱们进用户态之前留过指针的 `sscratch`，左边的 `t6` 接收它的旧值，右边的 `t6` 把自己原来的值交给它。因为读和写用的是同一个 `t6`，所以一条指令就把两个地方的内容交换了。咱们手里有了指针，用户的 `t6` 也还在。<RefLink :id="1" preview="CSRRW 读取 CSR 原值，并将源寄存器的值写入 CSR。" />

接着咱们检查取出来的指针是不是零。要是拿到的是零，咱们就跳去 `supervisor_fault`，免得往零地址写东西。正常的话，`user_registers sd` 会把 `x1` 到 `x30` 都存进咱们的上下文。您记得上回那句 `ld a0, 80(t6)` 吗？这回展开出来的是 `sd a0, 80(t6)`。执行完它以后咱们就能在 `context.args.first` 里找到用户的 `42` 了。

为什么咱们这时才看 `sstatus`？因为读它得借 `t0`，现在用户的 `t0` 已经存过了。陷入主管态的时候，处理器把刚才的模式记进了 `SPP`。如果您读到 `SPP` 为一，说明出事的时候咱们就在主管态，不能把内核自己的异常当成用户的请求往下办。上回留下的叹号这才派上了用场。

咱们再用一回 `csrrw`。这回写进去的是 `zero` 的值，所以读出用户 `t6` 的同时也把 `sscratch` 清成了零。此后内核要是又陷入了主管态，就不该继续拿着上个用户的指针了。您看紧跟着的 `sd`，偏移 `31 × 8` 的位置总算补齐，接着还把 `sepc` 写到了 `context.pc` 里面。

::: warning
笔者这里只给一次用户陷入写了入口。咱们在检查 `SPP` 以前就已经写过 `Context`。从交换到清零的这段时间里，`sscratch` 里还可能装着用户的任意数值。若保存现场的过程中又出异常，不能指望 `beqz` 替咱们认出所有坏指针。因为咱们还没给嵌套陷入写处理代码，所以请您别在中间插入可能出错的访存或函数调用。
:::

## 这次用 ret，还是用 sret？

请您在刚才的 `sd t0, CTX_PC(t6)` 后面接着写。写完了末尾的 `.balign 4`，再往下就是原来的 `supervisor_fault:`。保存后咱们就可以退出编辑器了。

```asm
    csrw satp, zero
    sfence.vma
    ld sp, 0(t6)
    kernel_registers ld
    addi sp, sp, KERNEL_FRAME
    csrr a0, scause
    csrr a1, stval
    ret

.balign 4
```

笔者想请您把 `boot/kernel.cpp` 里那对内层花括号再看一遍。等 `RunUser` 返回了，咱们打印结果，出了花括号，`space` 就要把整棵树还给页池了。要是处理器还在用这棵树翻译地址，等页池把原来的页表页拿去清零，连内核自己的映射都可能丢掉。所以咱们在离开汇编前把 `satp` 写回零，恢复了原来的 Bare 方式，再用 `sfence.vma` 清掉本核缓存的旧翻译记录。

页表都关了，咱们怎么还敢用 `t6` 指向的地址？因为 `context` 是 `KernelMain` 里的局部对象，放在咱们的内核栈上，刚才用的也是恒等映射。您换成用户虚拟地址 `0x10000` 可就不行了。

请您留意 `ld sp, 0(t6)`。执行到这里咱们才换回内核栈，拿到的是存放内核寄存器的栈帧起点。接着咱们从 `0(sp)` 读回 `ra`，从后面的各个位置读回其余寄存器。等加回了 128 字节，栈指针就回到了进入 `RunUser` 时的位置。

这时咱们已经在主管态，要回的是当初调用 `RunUser` 的那一行后面，所以普通的 `ret` 就够了。要是您又写了 `sret`，处理器要看的是 `sepc` 和 `SPP`，这会儿 `sepc` 还指着用户的 `ecall`，可咱们连地址翻译都关掉了！

请您再看看 `ret` 上面的两行。`scause` 里是陷入的原因，`stval` 可以带回与异常有关的附加信息。咱们按前面说好的调用约定把它们装进 `a0` 和 `a1`，C++ 那头取到的就是 `Trap` 里的 `cause` 和 `value`。这回 `a0` 里带走的数该是 8 了。<RefLink :id="2" preview="主管态陷入时 scause、stval、sepc 和 SPP 的含义。" />

## 请调试器帮忙找两次 42

咱们在第一个窗口重新编译并启动 QEMU。第二个窗口里请您查一下 `ret` 所在的行号，`grep` 加了 `-w` 就不会把 `sret` 也算进来了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-04 --target debug
```

```bash
cd ~/cppos-lab/mine
grep -n -w ret kernel/device/rv64/trap.S
gdb-multiarch -q build-04/kernel.elf
```

请您在 GDB 里把调用时的 `a0` 和 `ra` 记下来。咱们直接在 `from_user` 的第一条指令上停，这样就能看到执行 `csrrw` 以前的寄存器了。

```text
target remote 127.0.0.1:1234
tbreak *RunUser
continue
set $ctx = $a0
set $back = $ra
info registers sp
thbreak *from_user
continue
info registers sp a0 scause stval sepc sscratch t6 satp
si
info registers t6 sscratch
```

笔者摘出刚进入 `from_user` 时的寄存器值：

```text
sp             0x800000    0x800000
a0             0x2a        42
scause         0x8         8
stval          0x0         0
sepc           0x10004     65540
sscratch       0x80510ef0  2152795888
t6             0x0         0
satp           0x8000000000080400  -9223372036854250496
```

咱们只走了一条交换指令，`t6` 就成了 `0x80510ef0`，`sscratch` 成了零。这里的零是用户的 `t6` 恰好为零，跟后面咱们主动清掉它还隔了好几条指令。您再看 `sp` 和 `satp`，陷入的那一刻处理器可没自动把内核栈和原来的地址翻译方式换回来。

下面请您把 `65` 换成前面查到的 `ret` 行号，咱们在返回以前再找一次 `42`。

```text
tbreak kernel/device/rv64/trap.S:65
continue
x/i $pc
info registers sp ra a0 a1 satp sscratch
x/gx $ctx+80
x/gx $ctx+256
si
p $pc == $back
continue
quit
```

```text
sp             0x80510ee0  0x80510ee0
ra             0x8020059c  0x8020059c <KernelMain()+152>
a0             0x8         8
a1             0x0         0
satp           0x0         0
sscratch       0x0         0
0x80510f40:    0x000000000000002a
0x80510ff0:    0x0000000000010004
```

这回咱们在偏移 80 的位置找到了 `0x2a`。您再看偏移 256 处，刚开始咱们填的是 `0x10000`，现在变成了执行 `ecall` 的地址 `0x10004`。如果咱们把保存的值原样装回去，再次进入用户态就又执行了一遍同一条 `ecall`。<RefLink :id="3" preview="ECALL 把引发异常的指令地址写入对应的异常程序计数器。" />

还记得咱们从 `probe.S` 里读出来的 `73 00 00 00` 吗？以后要让用户从 `ecall` 后面接着跑，咱们就得把保存的 `pc` 往后挪四个字节。这回的程序只有两条指令，咱们到此就结束，没让它去执行后面的零。请您别给所有异常都加四，缺页处理好以后往往还得重新执行出错的指令。

笔者在 `ret` 上单步以后，`p $pc == $back` 得到的是 `true`。这才回到原来那次 C++ 调用的下一条指令。等咱们继续运行，第一个窗口里就有这两行了：

```text
U-mode ecall: 42
back in supervisor mode
```

您也许会觉得第二行打晚了。进入 `from_user` 的时候咱们早就在主管态了。可得等出了内层花括号，咱们检查过页池里的空闲页数回到了 256，才轮到打印第二行的 `Print`。咱们打印每个字符都得在主管态执行 `ecall`，所以这次轮到机器态的 OpenSBI 来处理了，不会再从咱们的 `from_user` 绕一圈。

## 换一个根本没有指令的地址呢？

您要是还想试一次，咱们不改源文件，只改调试器里的 `sepc`。请您重新启动 `debug` 和 GDB，按[上一回的办法](./05-sret.md)找到新镜像里 `sret` 的地址并停在上面。原来的入口是 `0x10000`，这次咱们请它从紧挨着的下一页开始运行。

```text
set $sepc = 0x11000
thbreak *from_user
continue
info registers a0 scause stval sepc
continue
quit
```

笔者在 QEMU 里读到的值是：

```text
a0             0x0      0
scause         0xc      12
stval          0x11000  69632
sepc           0x11000  69632
```

咱们还是进了同一个 `from_user`，可这次连给 `a0` 赋值的 `li` 都没机会执行，`scause` 报的是取指缺页。这里 `stval` 也给出了出错的虚拟地址，换个实现未必会提供同样多的信息。等您继续执行，串口报的就是 `panic: user ecall`。所以这个报错只能说明原因和数值没能同时满足要求。到底是咱们压根儿没执行到 `ecall`，还是程序给了别的数，您得回到刚才的断点看。

::: warning
咱们只给这次运行改过 `sepc`，重新启动 QEMU 就恢复了。要是您重新启动后仍然只看到 `!`，请看看 `fence.i` 后面是不是还留着临时加的跳转，`from_user:` 和 `supervisor_fault:` 之间有没有刚添的两段代码。若您看到 `panic: leaked tree`，请核对空闲页数的检查写在了内层花括号外面，别在 `space` 还活着的时候就要求页池收回那些页。
:::

笔者把刚才两回调试停过的位置放在了下面。请您选“正常入口 0x10000”，用下面的按钮逐个查看断点。等您走到 `from_user` 的时候，看看 `a0` 里装的是什么。等您切到“未映射 0x11000”再走到同一个地方，咱们就能从 `scause` 看出为什么这一回少走了两个用户态的断点。这里每次前进到的是下一个断点，中间可能执行了好几条指令。

<CpposTrapWalk />

## 把新的串口输出交给测试

现在咱们可以改启动测试了。请您在 Ubuntu 终端里敲 `cd ~/cppos-lab/mine`，用 `nano test/boot.cmake` 打开测试用的脚本，只替换文件开头的 `set(expected ... )`，后面运行 QEMU、按顺序找字符串的代码都不动。

```cmake
set(expected
    "U-mode ecall: 42"
    "back in supervisor mode")
```

如果您想和第 2 站下载的参考工程核对，可以逐个比较这次改过的文件。手写的注释和空行有点差异没关系，咱们尤其要留意汇编里保存、恢复的顺序。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
ref=~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch04-user-trap
diff -u "$ref/test/boot.cmake" test/boot.cmake
diff -u "$ref/kernel/device/rv64/trap.S" kernel/device/rv64/trap.S
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-04 -G Ninja -DBUILD_TESTING=ON
cmake --build build-04 --target check
tail -n 2 build-04/kernel.elf.serial.log
tail -n 2 build-04/kernel_ubsan.elf.serial.log
```

笔者这边 `host.pages` 和 `host.space` 仍然在 Linux 上跑，`rv64.kernel` 和 `rv64.kernel_ubsan` 各启动了一次模拟器，最后看到的是 `100% tests passed out of 4`。两份日志末尾都能读到刚才的两行。要是您只看见两项 Linux 测试，咱们得核对 `test/CMakeLists.txt` 里有没有两次 `cppos_add_boot_test` 调用，补齐了再重新配置构建目录。

咱们的用户程序到现在只有八个字节，还得寄存在内核的只读数据里。笔者想再给它添个函数，放几个有初值的变量，这回 `kProbe` 到 `probe_end` 之间该摆些什么呢？下一站咱们[把用户程序单独链接成一份 ELF](../ch05-elf/index.md)，让内核自己从文件里找入口和要装入的内容。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Trap Registers" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>

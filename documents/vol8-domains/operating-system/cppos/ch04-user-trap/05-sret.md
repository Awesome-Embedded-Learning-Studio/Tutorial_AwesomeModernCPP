---
title: "用户栈在 sret 之前就装好，sret 把处理器送进用户态"
description: "从 Context 装入用户寄存器，分别在 sret、用户入口和陷入入口停下，辨认哪条指令改变了 sp。"
chapter: 4
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用户栈在 sret 之前就装好，sret 把处理器送进用户态

咱们[上回开了地址翻译](./04-satp.md)，现在用户栈的那一页已经能在页表里查到了。请您找找 `trap.S` 里哪一句把 `0x800000` 写进了 `sp`。

找不到就对了。咱们到现在只在 C++ 里写了一句 `context.sp = memory::kUserTop`。笔者特地在这里停一回，因为待会儿调试的时候，您会看到一小段很怪的情形，内核的代码还没跑完，栈指针倒已经换成用户的了。

## 还剩下哪个寄存器能拿着指针？

咱们给 `RunUser` 传进来的头一个参数在 `a0` 里。根据前面排好的位置，咱们用 `ld ra, 8(a0)` 就能取出用户的返回地址。用户的栈指针呢？写 `ld sp, 16(a0)` 就行了。您不妨按这个办法一直写到 `x10`，看看会发生什么。

```asm
    ld a0, 80(a0)
    ld a1, 88(a0)
```

请您别把这两行放进工程里。头一行读的正好是 `context.args.first`。因为咱们用空花括号初始化了 `context`，又没给它的 `first` 另外赋值，所以读出来的是零。等咱们执行第二行，`a0` 里哪儿还有上下文的地址呀？这回要读的地址成了 `0 + 88`，咱们的页表连最下面那一页都没映射。

那咱们把 `a0` 留到最后再装不就行了吗？可以。笔者选了同样的办法，只不过挑了编号本来就在最后的 `x31`，它的别名是 `t6`。这样从 1 到 30 就能顺着排下来了。<RefLink :id="1" preview="x10、x11 和 x31 分别使用 a0、a1 和 t6 这几个名字。" />

请您在 Ubuntu 终端里打开上回的文件。

```bash
cd ~/cppos-lab/mine
nano kernel/device/rv64/trap.S
```

咱们在 `kernel_registers` 的 `.endm` 后面、`RunUser` 前的 `.balign 4` 上面，插进下面的宏定义。等您想把用户寄存器存回去的时候，给它传的操作就换成了 `sd`。

```asm
.macro user_registers op
    .irp index,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        \op x\index, (\index * WORD_BYTES)(t6)
    .endr
.endm
```

接着请您找到 `fence.i` 下面临时加的 `j supervisor_fault`，只把它换成下面的四行。文件最末尾还有一条同名的跳转，咱们留着它。`from_user:` 和 `supervisor_fault:` 之间也用不着添别的指令。

```asm
    mv t6, a0
    user_registers ld
    ld t6, CTX_T6(t6)
    sret
```

请您把宏里面的 `index` 换成 2 读一回。展开以后咱们得到了 `ld x2, 16(t6)`，而 `x2` 的别名正是 `sp`。只要它执行完了，栈指针就已经换好了，哪儿还用等 `sret` 呢？

您再看倒数第二句里的 `t6`，它既是算地址用的基址寄存器，又是接收数据的寄存器。算地址时用的是原来的 `t6`，等从偏移 `248` 的地方读完了，才拿读出来的用户 `t6` 覆盖它。到这儿咱们已经用不着这个指针了。下回要找它的时候，您可别忘了上回往 `sscratch` 写过什么。

::: warning
执行了 `ld sp, 16(t6)` 以后，咱们就不能随手调用内核函数了。比如您想在 `sret` 前面加个 `call Print`，函数往栈上保存寄存器的时候，用的就是用户栈的地址。刚才咱们写 `sstatus` 时没打开 `SUM` 位，主管态也就没有读写用户页的权限。咱们余下的加载指令只拿 `t6` 作基址，想看看寄存器就用外面的调试器。
:::

## 在 sret 前面停一次

请您在第一个窗口里编译刚改的汇编，咱们还是用 `debug` 等 GDB 连上来。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-04 --target debug
```

这回咱们不用猜宏展开以后有多少条指令。请您在第二个窗口里直接从反汇编找 `sret`，取它所在行最左边的地址。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
llvm-objdump -d build-04/kernel.elf | grep -w sret
gdb-multiarch -q build-04/kernel.elf
```

笔者这里是 `8020070a: 10200073`，冒号前面那个才是地址。请您在 GDB 里用自己的地址替换下面的 `0x8020070a`。星号表示咱们要停在指定的指令上。

```text
target remote 127.0.0.1:1234
tbreak *0x8020070a
continue
x/i $pc
info registers pc sp a0 sepc sscratch
p/x ($sstatus & 0x100)
info registers priv
```

笔者用 GDB 18.1 和 QEMU 11.2.0 做的实验，下面把关心的几行寄存器值放在了一起。您的调试器要是不认识 `priv`，就从后面的命令里去掉 `priv`，待会儿咱们还能从陷入原因核对 `ecall` 是在哪个模式执行的。

```text
pc             0x8020070a   0x8020070a <RunUser+206>
sp             0x800000     0x800000
priv           0x1          prv:1 [Supervisor]
a0             0x0          0
sscratch       0x80510ef0   2152795888
```

请您把 `sp` 和 `priv` 放在一起看。栈指针已经是 `0x800000` 了，处理器用的却还是主管态的权限。咱们刚才用 `0x100` 取出 `sstatus` 的第 8 位，您在这里应该得到零。等 `sret` 执行的时候，处理器要看的是 `SPP` 和 `sepc`，可不会拿栈指针的大小来决定往哪个模式去。<RefLink :id="2" preview="SRET 根据 SPP 选择返回的特权级，从 sepc 恢复程序计数器。" />

## 用户入口怎么没有函数名？

笔者头一回在这里敲了 `si`，本来想接着看看用户态的寄存器，结果调试器直接给了这么两行：

```text
[Inferior 1 (process 1) exited normally]
The program has no registers now.
```

为了让您也能停在用户程序的第一条指令上，咱们直接给目标地址下个临时硬件断点 `thbreak`，让 QEMU 在执行到它的时候停住，这样就不必往用户代码页里写断点指令了。要是您已经和笔者一样跑到了关机，就用 `quit` 退出这一回的 GDB。等您重新启动两边的命令，停回了 `sret` 再往下敲。

```text
thbreak *0x10000
continue
info registers pc sp priv
x/2i $pc
```

```text
Temporary breakpoint 4, 0x0000000000010000 in ?? ()
pc             0x10000    0x10000
sp             0x800000   0x800000
priv           0x0        prv:0 [User/Application]
=> 0x10000:    li  a0,42
   0x10004:    ecall
```

咱们这次总算在用户态了。您看，变的是 `pc` 和 `priv`，`sp` 还是原来的 `0x800000`。临时断点的编号会随之前下过的断点而变。

那 `??` 又是怎么回事？咱们给 GDB 的是内核镜像，`kProbe` 那串字节原来在内核的只读数据里。是咱们在运行时把它们搬到了用户页，链接器哪里知道 `0x10000` 这里该有个什么函数名呢？

请您用 `si` 执行 `li`，看看 `a0` 里有了什么。接下来的 `ecall` 咱们仍然在它要去的地方下断点。

```text
si
info registers pc a0
thbreak *from_user
continue
info registers pc sp a0 scause sepc
```

笔者在执行 `ecall` 以前看到 `pc` 是 `0x10004`，`a0` 里已经有了 `0x2a`。等进了 `from_user`，`scause` 变成了 `8`，`sepc` 记下的正是 `0x10004`。您不妨再看一眼 `sp`，处理器都回到主管态了，它指的还是用户栈。

笔者这里显示的函数名倒是 `supervisor_fault`，因为咱们还让它和 `from_user` 共用一个地址。咱们能从编号 8 认出刚才执行 `ecall` 的是用户程序，可别因为看见了这个函数名就以为内核出了错。

要是 `scause` 是十进制的 12，咱们遇到的是取指缺页异常。请您看 `sepc` 指向哪里，如果指的正是 `0x10000`，就回头查 `map` 用的是不是 `Access::kExecute`，再核对用户的页表项有没有 `U` 位。若连用户入口都没停到就关机了，您可以重开调试。这回咱们在 `sret` 前就给 `from_user` 下好断点，让提前发生的异常也有地方停。

请您再敲 `continue`，等第一个窗口打出了 `!` 再在 GDB 里敲 `quit`。上回咱们是自己跳去打的，这回是用户程序确实回来了，可内核紧接着就要用 `li a0, '!'` 把 `42` 覆盖掉了。下一篇咱们[把 42 带回等着的 C++ 函数](./06-ecall.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="RISC-V ABIs: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sepc and scause" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>

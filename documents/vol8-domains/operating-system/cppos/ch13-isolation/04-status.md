---
title: "让出错的进程退掉，Shell 收到的 141 是哪来的？"
description: "用已有的进程退出逻辑回收故障进程，把页故障原因编进退出状态，分别检查父进程已经在等和还没来得及等的情形。"
chapter: 13
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 让出错的进程退掉，Shell 收到的 141 是哪来的？

上回 `fault` 想读一个不该读的地址，咱们就让整个模拟器关了机。您可能已经在 `kernel/core/dispatch.cpp` 里找到笔者临时写上去的 `Require(false, "unexpected user trap");` 了。要是咱们把它删掉，光留下底下的 `return;`，是不是就能回到 `cppos>` 了？

咱们不妨往调用者那里退一步。`run_slice` 返回了，`Kernel::run` 接下来要选一个 `kReady` 的进程去运行。可刚才的 `fault` 仍然是 `kRunning`，假如 Shell 已经在等它退出了，`init` 等的又是 Shell，您打算选谁呢？就连等串口输入的进程也找不着，因为 Shell 得等 `Wait` 返回了才会去读下一行。

按照咱们目前的调度循环，这时候会走到检查进程是不是都回收了的地方，结果当然过不去。笔者想请您留意这个 `return`，它让咱们写的 C++ 函数返回了，进程表里却连一个进程的状态都没变。

## 能不能从下一条指令继续

请您打开 WSL 的 Ubuntu 24.04，回到自己写的 C++23 工程。咱们把正常系统调用的处理和刚才的故障放在一起看看。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
grep -nE 'context.pc|kExitMask|tasks_.finish|unexpected user trap' kernel/core/dispatch.cpp
grep -nE 'waiting_for|space.reset|kZombie' kernel/process/process.cpp
```

您找到 `caller.context.pc += rv64::kEcallBytes;` 的时候，想起来咱们为什么给 `pc` 加上 4 了吗？等系统调用办完了，用户程序得绕过刚才的 `ecall` 才能继续运行。那咱们也让 `fault` 绕过刚才的 `ld`，不就又能往下走了吗？

咱们写 `ecall` 的时候，用户程序和内核本来就约好了，由内核把事情办完了再从下一条指令接着跑。可一条没能读出数据的装载指令呢？它本来要给后续计算准备的值从哪里来？上回咱们碰巧把值扔进 `zero`，换成普通的程序，后面可能还指望用读到的值当数组长度。至于写不进去的 `sb`，就算您随便挪一下 `pc`，它该写的字节也并没有写进去。

而且您看[第二篇里 fault 的反汇编](./02-fault.md)，`0x1007e` 的 `ld` 到 `0x10082` 的 `ret` 隔了四个字节，`ret` 到 `0x10084` 的 `sb` 又隔了多少？才两个呀。咱们从第一站起编译用的指令集里就带着压缩指令扩展。咱们知道 `ecall` 有四个字节，可不能拿它的长度代替任意一条出错的指令。<RefLink :id="1" preview="RISC-V 的压缩指令扩展允许 16 位和 32 位指令混排。" />

您也可能听说过，有的操作系统在访问一个还没准备好的页时，会等数据取回来、映射建好了，再回去重试原来的指令。那得有办法知道这个地址本来就该允许访问，只是对应的页暂时不在。咱们上篇试的三次访问，哪一次应该由内核替它补齐权限呢？给用户程序开了读内核代码的权限，咱们前面费劲做出来的限制反而白做了。这里笔者选择结束发起这次访问的普通用户进程。

## 让父进程知道孩子出了什么事

咱们用过的 `Wait` 返回一个 `long`。拿到 `-1` 的时候，调用者知道自己没能等到一个合法的孩子。那孩子确实创建了，也运行了，偏偏跑到中途出错了，咱们还要不要返回 `-1`？您看 `user/system/shell.cpp` 的 `run_child`，要是这么做，用户见到的会是 `wait failed`，连这次等待到底有没有收到孩子的结果都说不清了。

笔者还是给 `Wait` 一份退出结果。咱们在 `Call::kExit` 里面拿 `UINT8_MAX` 跟用户交来的数按位与，留下的是最低八位，所以平时的退出码都在 0 到 255 之间。现在碰到没有主动调 `Exit` 的孩子，咱们也准备一个八位的数。最低七位留给出错的原因，剩下的最高位咱们填 1。

请您拿刚才读到的 13 算一次。咱们从最低位的第 0 位数起，最高的就是第 7 位了。所以把无符号的 1 左移七位（`1U << 7U`），得到的 `0x80` 恰好只有最高位是 1。您再把它减去 1，得到了低七位全是 1 的 `0x7f`。咱们用按位与 `&` 留下原因号的低七位，再拿留下来的数跟 `0x80` 做按位或 `|`，算出来的就是 141：

```text
  00001101    13
& 01111111   127
  00001101    13
| 10000000   128
  10001101   141
```

您把 13 换成 15，最低两位就都成了 1，得到的结果是 `10001111`，换成十进制就是咱们要找的 143。咱们在 Ubuntu 的 Bash 里面也能直接验算，`$((...))` 让 Bash 把括号里的算式算完，交给 `printf` 的就是算出来的数。

```bash
printf '%d\n' "$((128 | (13 & 127)))" "$((128 | (15 & 127)))"
```

::: warning
要是笔者写个用户程序自己 `return 141;`，您猜 Shell 会打印什么？照样是 `exit 141`，因为正常退出时内核保留了全部八位。反过来咱们把故障原因塞进低七位，超出七位的部分又丢掉了。所以您还得配合上一行 `fault: pid ...` 来读，不要把这个小实验当成 Linux 的信号编号或 `waitpid` 返回的状态格式。<RefLink :id="2" preview="Linux waitpid 另有区分正常退出和信号终止的检查方式。" />
:::

## 只改上回打印完以后的几行

请您敲 `nano kernel/core/dispatch.cpp`，找到上回刚改完的 `Kernel::run_slice`。咱们保留从 `StartSlice` 到 `Print("\n");` 的所有代码，把临时的 `Require(false, ...)` 和下面那句 `return;` 换成以下内容，原有的右花括号都不动。

```cpp
            constexpr uintptr_t kFaultFlag = 1U << 7U;
            Require(current.pid != process::kInitPid, "initial process fault");
            tasks_.finish(current,
                          static_cast<long>(kFaultFlag | (kTrap.cause & (kFaultFlag - 1U))));
            return;
```

您可能觉得这里怎么又写了一个 `Require`。咱们刚才决定结束的是普通的用户进程。要是连 1 号 `init` 自己也出错了，谁来等最外层的 Shell，谁又负责在它异常退出时重新启动它？笔者没给 `init` 再安排一个家长，所以这里仍然选择打印 `panic: initial process fault` 并关机。就连 `init` 自己调用 `Exit` 的时候，咱们也还要检查它交出来的低八位是不是零。

再请您看一眼上篇留下的 `else`。咱们只把已经认识的定时器中断和用户 `ecall` 单独分了出去，剩下的事件都进这里。您在代码里找不到 `if (cause == 13 || cause == 15)`。现在的教学环境只开了要用的中断，咱们才这么处理。要是以后又开了别的中断，咱们得把它认出来，不能把一次新的设备通知也算成用户程序犯了错。

这回咱们把完整的 `kTrap.cause` 打给人看，给父进程的却是刚算出来的短结果。您要是拿截短的原因去打印，将来两个高位不同的原因就看不出区别了。接着咱们顺着 `tasks_.finish` 往里走一趟，看看它会把结果送到谁的手里。

## 退出码怎么走进另一个进程的寄存器

请您翻到 `kernel/process/process.cpp` 的 `Processes::finish`。咱们不用改这个函数，不过得留意开头的 `caller.space.reset();`。还记得上篇汇编里面的 `csrw satp, zero` 和 `sfence.vma` 吗？咱们从用户态回来时已经切走了用户页表，现在才可以释放刚刚还在用的页。等 `reset` 把代码页和栈页都还给了页池，您就不能再指望从用户栈里翻出原来的参数了。

接着咱们还得照看出错进程自己的孩子。对普通的 `fault` 来说，这一圈什么也找不到。可要是换成带孩子的进程，咱们得把还留在表里的孩子改成没有父进程。已经是 `kZombie` 的孩子也不用再留着等一个永远不会回来的父亲了。您看咱们只改了一处调用，原来第八站写的退出处理又派上了用场。

这回请您往下找到给父进程交结果的部分。笔者把已经写过的代码放在这里，方便您把 `code` 换成 141 读一遍：

```cpp
auto* parent = find(caller.parent);
if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
    parent->context.args.first = code;
    parent->waiting_for        = 0;
    parent->state              = State::kReady;
} else if (parent) {
    caller.status = code;
    caller.state  = State::kZombie;
    return;
}
caller.state = State::kFree;
```

假如 3 号 `fault` 出错的时候，Shell 已经执行了 `Wait(3)`，咱们就能沿着 `caller.parent` 找到这个 Shell。请您把 `if` 读到最后，咱们查过父进程的状态还得看它在等谁。假如父进程等的是 4 号，咱们可不能把 3 号的退出码送过去。

等的确实是 3 号，咱们就把 141 填进 `parent->context.args.first`。您看清楚了，这里改的是父进程保存在内核里的 `a0` 副本。刚才出错的孩子自己的寄存器，再也用不着恢复了。等咱们把父进程改成 `kReady`，调度器又选中了它，`RunUser` 才会把这个 141 恢复到处理器的 `a0` 里。于是 Shell 里的 `Wait(3)` 就返回了 141。

那要是父进程刚从 `Spawn` 回来就用完了时间片，孩子却在父亲调用 `Wait` 以前出了错呢？您看第二个分支，咱们把 141 留在孩子的 `status` 里，状态变成 `kZombie` 就返回了。父亲正在等别的孩子也走这里。等它来调 `Wait(3)` 的时候，`Processes::wait` 会核对 3 号的 `parent` 是不是调用者的编号，确认了父子关系才把 141 交出去，随后才把孩子占的位置改成 `kFree`。

您可别觉得中间的 `return` 多余。要是咱们让这个分支也走到了底下的 `kFree`，存下来的结果还没来得及让父亲看一眼，位置就给别人用了。要是连父进程都已经不在了，当然也就没人会来取结果了，咱们可以直接把位置还回去。

## 终于不用重新开三次机了

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target run
```

等 `cppos>` 出来了，咱们依次敲 `fault`、`fault kernel` 和 `fault text`，每次都等提示符回来了再敲下一句。笔者这回还接着运行了 `hello`，看到它打的招呼才敲 `exit` 关机。

```text
cppos> fault
fault: pid 3 cause 13 address 0
exit 141
cppos> fault kernel
fault: pid 4 cause 13 address 2149580800
exit 141
cppos> fault text
fault: pid 5 cause 15 address 65536
exit 143
cppos> hello
hello from user
cppos> exit
all processes reaped, free pages: 256
```

咱们终于看到进程号接着往后数了。要是您仍然在第一回就回到了 Ubuntu，回头查查 `run_slice` 里临时写的 `Require(false, ...)` 还在不在。要是原因号底下多了句 `panic: unreaped process`，咱们得查 `finish` 有没有执行到，还有写回的究竟是 `parent` 还是 `caller` 的状态。要是 `fault` 的同一行消息不停重复，您按 `Ctrl+C` 停掉这一回模拟，检查是不是又把出错的进程送回了原来的 `pc`。

这里笔者还想请您多问一句。三次 `fault` 以后都出现了 `cppos>`，可第十二站咱们还让 `init` 在 Shell 异常退出的时候重新启动它呀。要是换了个 Shell，您从提示符上看得出来吗？[下一篇咱们查两回进程号](./05-prompt.md)，顺便看看出错以前写的文件还在不在。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="C Extension for Compressed Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/c-st-ext.html" />
<ReferenceItem :id="2" author="Linux man-pages" title="wait(2) — wait for process to change state" url="https://man7.org/linux/man-pages/man2/wait.2.html" />
</ReferenceCard>

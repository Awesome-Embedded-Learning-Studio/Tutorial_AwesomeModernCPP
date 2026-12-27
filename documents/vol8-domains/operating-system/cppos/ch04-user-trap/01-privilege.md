---
title: "从主管态到用户态，处理器怎么走过去？"
description: "在上一站的内核里查一次 satp 和固件的异常委托，看看普通函数调用还缺了什么。"
chapter: 4
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从主管态到用户态，处理器怎么走过去？

咱们在[上一站](../ch03-sv39/index.md)往 `0x10000` 写过一串字符。现在笔者想把字符换成指令。既然地址都知道了，咱们在 C++ 里把这个数转成函数指针就可以调用了吗？

您不妨翻到 `kernel/memory/space.cpp` 里的 `Space::read`。上回咱们传进去的明明是 `0x10000`，最后交给 `CopyBytes` 的却是 `page->words` 里面的一段。中间还调用了 `walk`，沿着 `Space` 的页表找到了存放字符的物理页。

要是您把 `first.read` 换成 `second.read`，哪怕传的地址一模一样，咱们读到的也可能是另一个字符。这就是为什么说每个用户程序可以有自己的地址空间。可要是把地址写进了函数指针，处理器到哪儿找这个 `first` 或者 `second` 呢？

## 到关机前看一眼

请您在 WSL 的 Ubuntu 24.04 终端里回到自己的工程。这时候 `mine` 里的源码应该和第 3 站末尾的一样。咱们另开一个构建目录，仍然用第一站选好的 Clang 编译 C++23 内核，然后交给 QEMU 模拟的 RV64 计算机运行。

如果您上回手动指定过 OpenSBI，咱们新建的 `build-04` 可不会去 `build-03` 里找固件路径。请您在下面 `cmake -S` 那行末尾再加上 `-DCPPOS_SBI=...`，把省略号换成原来用的固件绝对路径。往后咱们每换一个构建目录都得加一回。要是您直接运行 QEMU，就把 `-bios default` 里的 `default` 换成同一个绝对路径。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-04 -G Ninja -DBUILD_TESTING=ON
cmake --build build-04 --target check
tail -n 2 build-04/kernel.elf.serial.log
```

```text
Sv39 ok: private frames, read-only page protected
page tables released
```

如果您看到的是更早的 `free pages`，不妨看看 `boot/kernel.cpp` 里写到了哪儿。上回咱们在 `KernelMain` 里写了 `Space first` 和 `Space second`，在退出那对花括号以后才检查余下的页数。

要是 CMake 没找到交叉工具链的头文件，您可以用 `ls "$CPPOS_RV64_CXX_HEADERS/memory"` 确认文件还在。然后咱们给配置命令补上 `-DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"`，这样能把上回缓存的路径一并改过来。

咱们不改源码，就拿刚才通过检查的内核来调试。请您在原窗口敲：

```bash
cmake --build build-04 --target debug
```

请您另开一个 Ubuntu 窗口来操作调试器。因为编译的事情已经做完了，咱们在这里不必再设头文件路径。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build-04/kernel.elf
```

咱们把临时断点下在 `Space::string` 的开头。等调试器停下来的时候，咱们还没读出第一个字符，两棵树可都活得好好的。

```text
target remote 127.0.0.1:1234
tbreak Space::string
continue
info registers satp
continue
quit
```

笔者在这里读到的 `satp` 是 `0`。这个寄存器是主管态用来选择地址翻译方式、指定根页表的地方。零对应的方式叫 Bare，处理器压根儿没用上咱们的页表。<RefLink :id="1" preview="satp 的 MODE 字段选择 Bare 或分页方式。" />

那咱们上回怎么还能读出不同的东西呢？因为查表的是咱们自己写的 C++ 函数。要是您这会儿让处理器去 `0x10000` 取指令，它找的就是物理地址 `0x10000`，跟咱们刚才找到的那一页毫无关系。

::: warning
要是您这里读到 `Invalid register`，咱们可以在 GDB 里敲 `info all-registers`，核对当前版本的 QEMU 向调试器提供了哪些寄存器。缺了一项并不表示这项的值是零。若程序已经退出了，您得重新启动 `debug` 再连接。要提前停下正在运行的程序，您可以在 GDB 里按 `Ctrl+C`。接着咱们敲 `kill`，回答了 `y` 再用 `quit` 退出。
:::

## 把页表交给处理器以后，能不能用 call？

笔者故意把问题分了两回问。假使咱们已经让处理器按第一棵树翻译地址了，再往下执行一条普通的函数调用，处理器凭什么知道被调用的函数是个应用程序呢？

您在 Ubuntu 里写的程序可以调用自己写的函数，也可以调用库里的函数。假如每次调用都能改变程序的权限，那咱们只要找到内核里某段代码的地址，岂不就能随意使唤内核了？RISC-V 把处理器当前拥有的权限另作记录。普通的调用能改下一条指令的地址，能留下返回地址，却不改变当前的特权级。

咱们回到第一个终端，翻翻开机时的串口记录。笔者用 OpenSBI 1.3 跑的时候，开机消息里夹了个零字节，`grep` 只告诉咱们二进制文件里有匹配的内容。可咱们还得看清楚固件打印的数呀。请您给 `grep` 加上 `-a`，就能让它按文本来读了。

```bash
cd ~/cppos-lab/mine
grep -aE 'Next Address|Next Mode|MEDELEG' build-04/kernel.elf.serial.log
```

笔者换用 OpenSBI 1.8.1，读到了下面几行：

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Mode           : S-mode
Boot HART MEDELEG           : 0x0000000000f4b509
```

您看，固件连下一段代码的地址和运行模式都分了两行写。开机的时候，OpenSBI 在机器态（M 模式）安排好了这两项，咱们的内核从 `0x80200000` 开始在主管态（S 模式）运行。前面咱们拿来试验的程序也全写在内核里面，自然享有跟内核一样的权限。

咱们希望接下来那段程序在用户态（U 模式）运行。拿刚才的 `satp` 来说，咱们在内核里可以写这个寄存器，用户程序却不能自己换掉内核给它选的页表。再看看咱们上回给内核做的那两段恒等映射，页表项里都没有 `U` 位的标记。所以即便用户程序知道内核在哪儿，也不能循着这两项去读写内核的内存。

那咱们在主管态 `call` 一下标了 `U` 的代码页会怎么样？即使页表已经选对了，主管态也不能执行用户页上的指令。要是为了让 `call` 成功就把 `U` 去掉，您倒是能在主管态运行这段代码了，可它也就有了跟内核一样的权限。<RefLink :id="1" preview="Sv39 的用户页权限，以及主管态取指的限制。" />

## 用户程序还没跑过，怎么就要返回了？

咱们不妨倒过来想。假如用户程序已经跑起来了，执行了一条要求内核帮忙的指令，处理器就得暂停原来的程序，转去执行咱们指定的处理代码。咱们把这个过程叫作陷入（trap）。等内核办完了事情，咱们还得把执行权还给原来的程序。要是照着函数返回的写法用一条 `ret`，它只会去找 `ra` 里的返回地址，怎么把权限也一并还原呢？

陷入主管态的时候，处理器把停下来的地址记在 `sepc` 里，把原来的模式记在 `sstatus` 的 `SPP` 位里。咱们用 `sret` 返回的时候，处理器就从 `sepc` 里取出下一条要执行的指令地址。要是 `SPP` 记的是零，咱们就回到了用户态，记的是一就回到了主管态。<RefLink :id="1" preview="sstatus.SPP 和 sepc 在陷入及返回时的含义。" />

这就有意思了。要是咱们自己往 `sepc` 里填一个 `0x10000`，再把 `SPP` 清成零以后执行 `sret` 呢？处理器不要求咱们证明这个用户程序以前来过。至于程序第一次用的栈在哪儿、寄存器里放些什么，咱们还得另外安排，`sret` 连 `sp` 都不替咱们改。

那用户程序办完了事情，怎么通知内核呢？笔者打算请它执行 `ecall`。您要是记得[上回请求关机](../ch01-boot/08-shutdown.md)用的也是它，那咱们就得弄清这回会不会又跑到固件里面去。

## 同一条 ecall，交给谁处理？

咱们再看固件打出来的 `MEDELEG`。机器态的固件可以把某些异常交给主管态直接处理，这就叫异常的委托。比如固件想交出编号 8 的异常，就把这个寄存器的第 8 位设成 1（位号从 0 算起）。您在终端里可以拿刚才读到的数试算一下，换固件的话请换成自己的数：

```bash
mask=0x0000000000f4b509
echo $(( (mask >> 8) & 1 ))
echo $(( (mask >> 9) & 1 ))
```

笔者这里依次是 `1` 和 `0`。执行 `ecall` 时的特权级决定了异常号，咱们拿着这个号再去查 `MEDELEG`。比如咱们在用户态执行 `ecall`，处理器报的是异常 8。刚才您算出来的第 8 位是 1，所以咱们在主管态就能处理它。等咱们的内核在主管态执行同一条指令，报的却是异常 9。您再看第 9 位，那里填的是 0，这一回就得交给机器态的 OpenSBI 了。<RefLink :id="2" preview="各模式的环境调用异常有不同的编号，可分别委托。" />

要是固件把第 8 位也清成了零呢？咱们的用户程序一行都没改，报的当然还是异常 8，可这回处理器就直接进入机器态了。您看，从确定异常号到按委托位选择处理它的模式，处理器都用不着看咱们填的服务号。

如果您的固件没打印 `MEDELEG`，咱们就等用户程序陷入主管态的时候，看看 `scause` 的值是不是 8。这里咱们读的是异常号，可别去取 `scause` 的第 8 位呀。要是您从固件打印的 `MEDELEG` 算出第 8 位为零，笔者建议您核对 QEMU 的 `-bios` 选项，回到前面用过的 OpenSBI 配置。咱们的内核在主管态，不能直接改机器态的委托寄存器。

咱们原来用 `write` 往用户页里写了一串字符。这回想在 `map` 建立映射的时候就放进去两条指令，C++ 从哪儿拿到它们的字节呢？请您保留 `build-04`，咱们[请汇编器算一算](./02-probe.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sepc, satp and Sv39" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Machine Trap Delegation and Environment Call" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>

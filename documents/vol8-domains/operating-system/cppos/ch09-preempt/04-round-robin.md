---
title: "这回轮到 mark 了，busy 从哪儿接着算？"
description: "对照打开和关闭 StartSlice 的串口记录，跟着轮转调度找到 mark，再把三次中断保存的地址对回 busy 的循环。"
chapter: 9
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

# 这回轮到 mark 了，busy 从哪儿接着算？

上回咱们[故意让内核慢了二十毫秒](./03-interrupt.md)，`mark: running` 倒是如愿挤进了两行字中间。可是笔者把地址一查，处理器打断的是 `Write` 回来时的 `ret`。这就有意思了，咱们一路惦记着那一亿轮循环，结果到 `mark` 打印的时候，`busy` 可能还没来得及往栈上写下循环里的第一个数。

咱们这回用原工程，里面没有上回多等的那二十毫秒。请您打开 `user/diagnostics/busy.cpp`，看看循环里还留没留着第一篇加的 `Yield()`。要是您还没删，记得把外面包着它的那个 `if` 也一起去掉。

## 让测试认一认这几行字的次序

请您打开 WSL 里的 Ubuntu 终端，用下面的 `pwd` 确认咱们回到了 `mine`。您再看看原工程的 `run_slice`，开头应该已经有了 `StartSlice()`。上回打印的 `inside write` 和 `timer, pc=` 都留在 `lab/late-timer` 里。

```bash
cd ~/cppos-lab/mine
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano test/boot.cmake
```

咱们在文件开头找到 `set(expected`，把原来的清单换成下面这样。以前检查父进程等待的几行都留下，您只要在 `wait: reaped once` 后面添四行就行了。

```cmake
set(expected
    "child: running"
    "child: resumed"
    "wait: status 37"
    "hello from user"
    "wait: reaped once"
    "busy: begin"
    "mark: running"
    "busy: end"
    "test: both children exited"
    "all processes reaped, free pages: 256")
```

笔者想请您再往下看几行。找到清单里的一个 `event` 以后，咱们又调了 `string(SUBSTRING ...)`。请您看看它从哪儿开始截取，刚找到的字连同前面的内容都去掉了，下一回只在剩下的部分里找。要是 `busy` 早早写完了 `end`，等咱们找到了 `mark`，原来那句 `end` 也跟着给去掉了。您不妨猜猜看，这会儿再去剩下的串口记录里找 `end`，测试该报哪一句错？

```bash
cmake --build build-09 --target check
tail -n 10 build-09/kernel.elf.serial.log
```

笔者跑完了 `host.pages` 和 `host.space`，接着又跑了 `host.elf` 和 `host.process`。剩下两项咱们都在 QEMU 里跑，一份是咱们平常用的内核，另一份还开了未定义行为检查。笔者在 Arch 上用 CTest 4.5.2，末尾看到的是：

```text
100% tests passed out of 6
```

您用 Ubuntu 24.04 的 CTest 3.28.3，同样的结果会多写出失败的项数：

```text
100% tests passed, 0 tests failed out of 6
```

只要六项都跑了而且没有一项失败，咱们就可以把普通内核的串口记录拿出来看看。

```text
child: running
child: resumed
wait: status 37
hello from user
wait: reaped once
busy: begin
mark: running
busy: end
test: both children exited
all processes reaped, free pages: 256
```

您要是还留着[第一篇的串口记录](./01-busy.md)，咱们也把它末尾的五行拿出来看看：

```bash
tail -n 5 build-09/coop.log
```

您看，两边的 `test` 都拿到了两个零，内核也都收回了 256 页。偏偏 `mark` 跑的时间不一样。如果咱们只检查最后剩了多少页，哪怕把定时器的驱动整个拿掉，这个测试也发现不了。

## 谁让 mark 跑在了前面？

您回去看上篇加的那个 `if`，笔者可是连 `mark` 的名字都没写。它只把当前进程的状态改成 `kReady`，接着就 `return` 了。那又是谁挑中的 `mark` 呢？

请您打开 `kernel/core/dispatch.cpp`，找到 `Kernel::run` 里面的循环。刚才的 `run_slice` 就是从这儿调的，咱们看看它返回后会接着做什么。

```cpp
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
```

下一轮又得调 `tasks_.next()` 了。咱们打开 `kernel/process/process.cpp`，看看 `Processes::next()` 怎么挑人。第七站写这段代码的时候，进程还是自己调 `Yield` 让出来的。现在换成了定时器叫它停下，咱们竟然连一行都不用改。

```cpp
Process* Processes::next() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[cursor_];
        cursor_    = (cursor_ + 1) % slots_.size();
        if (slot.state == State::kReady) {
            slot.state = State::kRunning;
            return &slot;
        }
    }
    return nullptr;
}
```

咱们拿这次正常启动的次序数一数。`parent` 占着下标为 0 的位置，原来 `worker`、`hello` 用过的位置都已经还回来了。因为 `spawn` 每次都从数组的开头找空位，接下来 `test` 就占了下标 1，`busy` 和 `mark` 接着用了 2 和 3。您别把这里的下标当成进程编号，前面已经有两个进程退出了，空出来的位置可以重用，可咱们分出去的编号还在往上加。

当初挑中 `busy` 的时候，咱们拿了下标 2 的引用，紧接着 `cursor_` 就走到了 3。这时候您看，下面的 `if` 都还没执行。等这次时间到了，咱们虽然把下标 2 改回了就绪，再调 `next()` 却是从 `cursor_` 记下的 3 开始找。`mark` 已经在那儿等着了，自然就轮到了它。

请您点“下一步”，等到了“mark 退出”，看看 `busy` 和 `mark` 各是什么状态。等您勾上“对照实验：不启用定时抢占”，咱们再从头走一遍。退出的次序变了吗？

<CpposTaskWalk scene="timer" />

咱们把勾去掉再看 `mark` 退出的那一步。父进程 `test` 明明已经在等了，怎么 `mark` 还有个僵尸状态呢？您回忆一下，`test` 在等的是 `busy` 的编号。咱们在 `finish` 里面比过 `waiting_for`，发现等的另有其人，只能把 `mark` 的退出码留下，等到 `test` 调了 `Wait(kMark)` 再来取。要是随便哪个孩子退出了都叫醒 `test`，上回写的那次按编号等待就白写了。

咱们从下标 4 接着往后找，到了进程表末尾就回到 0。还记得 `parent` 等的是谁吗？它在等 `test` 的结果，偏偏 `test` 等的又是 `busy`，所以这回找到的还是下标 2。后面就算时间又到了一回，`mark` 已经退出了，您再让 `next()` 找一圈，它能选的也只有 `busy`。这就是咱们用的轮转调度，每回从上次选中位置的后面接着找，绕完一圈正好也把上回选中的位置看了一遍。

咱们说定时器能抢占用户程序，说的是哪怕程序自己没让出处理器，时间到了内核也能叫它停下来，重新挑选就绪的进程。下一回就非得换成别的程序吗？您刚才也看到了，只有 `busy` 就绪的时候还得选它。演示里省掉了 `busy` 独自运行的那些时间片，笔者想请您把其中的几回打印出来看看。

## 把打断循环的那条指令找出来

请您另做一份副本，别沿用上回那个慢腾腾的 `Write`。这次咱们不改 `busy`，只在内核已经认出了定时器中断以后，记下用户进程的名字和刚才保存的寄存器。要是 `timer-pc` 已经用过了，请您另取一个新名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/timer-pc && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/timer-pc/
cd ~/cppos-lab/lab/timer-pc
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/core/dispatch.cpp
```

请您在副本里找到 `Kernel::run_slice`，认准处理定时器中断的分支。咱们要在它把进程改回就绪以前取样：

```cpp
        if (kTrap.cause == rv64::kTimerInterrupt) {
            // 在这里插入下面的取样代码
            current.state = State::kReady;
            return;
        }
```

咱们用一个静态局部变量记录已经打印了几次，出了函数再进来，也接着上回的数往下记。

```cpp
            static unsigned samples = 0;
            if (samples < 3) {
                ++samples;
                Print(current.name);
                Print(" cause=");
                Decimal(kTrap.cause);
                Print(" pc=");
                Decimal(current.context.pc);
                Print(" a0=");
                Decimal(current.context.args.first);
                Print("\n");
            }
```

您看最后一个 `Decimal`，咱们在用户程序的寄存器里面找 `a0`，得去 `Context` 的 `args.first` 取。因为这时候内核自己也调了好几次函数，内核手上正在用的 `a0` 早就不是刚才用户手上的那个数了。

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 8
```

```text
busy: begin
busy cause=9223372036854775813 pc=65698 a0=831442
mark: running
busy cause=9223372036854775813 pc=65698 a0=1664641
busy cause=9223372036854775813 pc=65698 a0=2497840
busy: end
test: both children exited
all processes reaped, free pages: 256
```

好长的一个数！笔者每次看到十进制的中断原因，都得请终端帮忙换成看得懂的十六进制。请您把头一次记录里的 `cause` 和 `pc` 填到下面的命令里，接着查同一个副本编出来的 `busy.elf`。

```bash
printf '0x%x 0x%x\n' 9223372036854775813 65698
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | tail -n 24
```

```text
0x8000000000000005 0x100a2
```

前一个数正是咱们在 `cpu.hpp` 里面写的定时器中断原因。后面这个地址落在第一篇的 `bne` 上，咱们再往回看两条指令。

```text
1009e:       sw      a0, 0x4(sp)
100a0:       addiw   a0, a0, 0x1
100a2:       bne     a0, a1, 0x1009e <.text+0x9e>
```

您看头一次记录里 `a0` 的值是 `831442`。咱们刚把一个数写到了栈上，又给寄存器加了一，接下来要做的就是比较。所以这时栈上 `progress` 的值还比寄存器少一，刚才那次写进去的是 `831441`。要是笔者不看地址就拿 `a0` 报已经算了多少轮，连这一轮算完了没有都容易讲错。

接下来 `mark` 已经打印过了，咱们又在同一条分支上看到了更大的数。现在您可以回答，为什么时间到了不能顺手把 `a0` 清成零，或者给 `pc` 加四了。您看刚才的反汇编，`0x100a2` 加四到了 `0x100a6`，连往回跳的判断都没了，程序径直就走到了循环外面。

::: warning
请您用自己的反汇编认寄存器。要是换了编译器，计数用的未必是 `a0`，中断的位置也未必三回都落在 `bne`。咱们为了观察又往内核加了打印，后面的时间也会跟着变。上面这些数只说明这次运行到了哪里，您可不能拿它来规定每个时间片一定能算多少轮。
:::

## 把时间片加长一倍，计数会正好翻番吗？

咱们还在 `lab/timer-pc` 这个副本里，刚好把寄存器的值也打印出来了，笔者想请您把第二篇算出来的时间改一改。还记得 `timer_config.h` 里面的两个数吗？您打算把哪一个乘二？

要是您记得计时器一秒钟走多少格是平台定的，那就只剩 `kSlicesPerSecond` 能改了。可这里写的是每秒分多少份，咱们想把每一份加长一倍，反倒得把原来的一百除以二。请您打开 `kernel/drivers/timer_config.h`。咱们把 `kSlicesPerSecond` 改成 `50`，保留原来的 `kTicksPerSecond`，再跑一回刚才的实验。

```bash
cd ~/cppos-lab/lab/timer-pc
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 8
```

```text
busy: begin
busy cause=9223372036854775813 pc=65694 a0=1664775
mark: running
busy cause=9223372036854775813 pc=65698 a0=3331316
busy cause=9223372036854775813 pc=65694 a0=4997848
busy: end
test: both children exited
all processes reaped, free pages: 256
```

咱们改的是每次调度给出的时间片。您看 `run_slice` 开头的 `StartSlice()`，不管选中的是 `test` 还是 `busy`，咱们这回都按二十毫秒算截止时间。要是进程中途阻塞或者退出了，当然也就用不完这二十毫秒。

笔者这回取到的三条记录都来自 `busy`。您看，连头一次停下来的地址也变了。咱们敲一句 `printf '0x%x\n' 65694`，这回拿到的是 `0x1009e`。您往上翻，正好又回到了 `sw`。刚才中断来的时候已经加了一，下一条要执行的是比较用的 `bne`，现在却是比较完了，刚跳回来准备把新的数写到栈上。

咱们拿两个时间片各自头一次打印的数做个比较。原来 `a0` 里的 `831442` 翻一倍应该是 `1662884`，这回咱们却看到了 `1664775`。看起来多算了一点儿，差的还不止一两轮。您要是把十毫秒的实验再往下看一行，第二次中断时累积的数已经是 `1664641`，倒是跟这次二十毫秒时看到的数接近得多。

咱们原来给的明明都是十毫秒，为什么头一个时间片里算得少了些？您想想，头一次轮到 `busy` 的时候，`StartSlice` 刚读完时间就能执行循环里的 `sw` 吗？咱们还得进入用户程序，算出开头那串字的长度，等 `Write` 把字打完了才轮得到它。可等第二次轮到了 `busy`，咱们从保存的 `pc` 接着算，连 `Main` 的开头也不用走了。要是您直接把头一个数乘二，就相当于把开头打印所花的时间也扣了两回。

这里笔者只能根据代码指出两次运行经过的地方不同。咱们没有把每个函数分别计时，您要是拿差出来的一千多轮去换算串口每写一个字要多久，里面还混着切换页表和恢复寄存器的时间。要算串口的开销，还得把读时间的地方移到真正写串口的前后。

还有个挺实际的问题。要是咱们一次让 `busy` 连算二十毫秒，`mark` 等着打字的时间也跟着长了。可您把时间片改得特别短，`busy` 一共要算的轮数又没少，咱们就得更频繁地进出内核。哪怕只剩下 `busy` 还能运行了，挑了一圈又挑回它自己，保存和恢复寄存器的指令也已经执行了。笔者这里选十毫秒是为了做实验方便，您要是问多长最合适，还得看您希望哪个程序早些得到处理器，又愿意为此多花多少时间在进出内核的路上。

请您把副本的 `kSlicesPerSecond` 改回 `100`，再跑一遍上面的构建和运行命令。下面咱们回到没加打印的版本。要是同时改了时间片和打印，回头可就说不清哪处改动影响了结果。

## 去掉 StartSlice，mark 还进得来吗？

上回咱们只去掉了打开中断的那句代码，固件仍然接到了设置时间的请求。笔者这回想把整个调用去掉，看看现在的内核能不能跑出第八站的次序。这样咱们就不用换回第八站的内核了，连刚刚添好的自动测试也能原样用上。

刚才为了看清楚地址，咱们已经改了副本。请您回到 `mine` 再取一份没加打印的代码。请您打开新副本的 `kernel/core/dispatch.cpp`，找到 `run_slice` 的开头。咱们只在 `StartSlice();` 前面加上 `//`，下面辨认中断的 `if` 原样留着。

```bash
cd ~/cppos-lab
mkdir lab/no-preempt && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/no-preempt/
cd ~/cppos-lab/lab/no-preempt
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/core/dispatch.cpp
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

```text
busy: begin
busy: end
mark: running
test: both children exited
all processes reaped, free pages: 256
```

您看，哪怕辨认中断的 `if` 还在，咱们不去约下一次中断，那个分支也就没机会替 `busy` 改状态了。咱们就留在这个副本里，单独跑一次普通内核的测试：

```bash
ctest --test-dir build-09 -R '^rv64\.kernel$' --output-on-failure
```

您看，按前面找字符串的办法，脚本找到了 `mark: running`，后面却再也找不到 `busy: end` 了。如果您看到 `Missing or out-of-order event`，说明咱们的测试确实查出了打印次序的变化。

请您把副本里的 `StartSlice();` 恢复，等您重新构建了 `kernel`，再敲一遍刚才的 `ctest` 命令。确认单项测试通过了，咱们回到 `mine`，让原工程里的两份内核分别再跑三遍。`until-fail:3` 的意思是每项最多跑三遍，哪次失败了就停止重复那一项。<RefLink :id="1" preview="CTest 的 --repeat until-fail 选项。" />

```bash
cd ~/cppos-lab/mine
cmake --build build-09 --target check
ctest --test-dir build-09 -R '^rv64\.' --repeat until-fail:3 --output-on-failure
```

笔者这里最后是 `100% tests passed out of 2`。您别看只报了两项，往上翻能看到每份内核都跑了三次。咱们还可以直接在终端里看内核的输出：

```bash
cmake --build build-09 --target run
```

请您打开 `cmake/qemu.cmake`，看看咱们给 QEMU 传的参数有什么不同。自动测试比 `run` 多了下面这组选项：

```text
-icount shift=2,sleep=off
```

咱们手动做对照的时候也加了这一段。按 QEMU 的算法，`shift=2` 让虚拟时间每条指令前进二的二次方纳秒，算下来每条指令就占了四纳秒。咱们还指定了 `sleep=off`，哪怕虚拟处理器都睡着了，虚拟时间也能直接走到下一次定时事件发生的时刻。这样咱们让同一份程序重复跑的时候，您电脑上同时运行的其他程序，对里面的计时次序影响就小些。<RefLink :id="2" preview="QEMU 虚拟指令计数、时钟推进及 sleep 选项。" />

您要是拿十毫秒除以四纳秒，得到的就是二百五十万。再看看咱们刚才找到的三条循环指令，难怪咱们头一次看到的数在八十三万附近。可这段时间里还执行了进入用户态的代码、第一次打印和系统调用，您不能把二百五十万全算给循环。更不能拿这个数去推一块 RISC-V 开发板的主频，模拟器在这里根本没算每条指令实际要花的处理器周期数。

平常咱们用 `run` 没加这组选项，看到的打印次序就可能不一样。比如 `test` 创建好了 `busy`，要是还没来得及创建 `mark` 就用完了时间片，头一次轮到 `busy` 的时候，进程表里根本还没有 `mark` 的位置。所以您碰到次序不同，请用相同的内核和参数重跑，再看中断原因和地址。咱们用自动测试固定的是这次实验想观察的次序，可不能由此保证任意两个程序都能在十毫秒以内分到自己的时间片。

到这里咱们已经有好几个能独立运行的程序了，偏偏想知道都有哪些程序，还得跑到 Ubuntu 里面去翻编译时用的 `cmake/rv64.cmake`。下一站笔者想请您[给这些程序安个家](../ch10-ramfs/index.md)，让系统里的 `ls` 自己把名字列出来。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Kitware" title="CTest command-line reference" url="https://cmake.org/cmake/help/latest/manual/ctest.1.html" />
<ReferenceItem :id="2" author="QEMU Project" title="System Emulation: Invocation, -icount" url="https://www.qemu.org/docs/master/system/invocation.html" />
</ReferenceCard>

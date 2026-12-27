---
title: "敲下一个 K，哪个进程能读到它？"
description: "沿用第十一站的内核，给用户程序添一个阻塞的 Read，让调度器轮询 OpenSBI 串口，没字可读时也能等下去。"
chapter: 12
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

# 敲下一个 K，哪个进程能读到它？

咱们[上回查保存失败会不会弄坏旧文件](../ch11-files/07-preserve.md)的时候，在 `parent` 里写了句 `run_child("write", "note hello from RAM")`。笔者现在想改个字。您能不能等屏幕上有了 `file round-trip ok`，再敲个 `hi` 替掉原来的 `hello`？

恐怕还没等咱们把手放到键盘上，QEMU 就已经退出了。就算您赶得及，程序里又有哪一句会接收您敲进去的字呢？咱们一直在往串口上写东西，还一次都没读过它送来的字。

笔者想做个小实验。等开机打出了 `"key> "`，请您故意晾它几秒钟。然后咱们只敲一个大写的 `K`，看看回车键还没碰的时候屏幕上能不能出现 `got: K`。取一个字节连存字符串的数组都省了，不过要让程序安安静静地等上这几秒钟，咱们还得回去改改第九站的调度循环。

## 从串口取一个字节，暂时没有怎么办？

请您打开 WSL 里的 Ubuntu 终端，回到第十一站写完的 C++23 工程。等原来的八项测试都过了，咱们从第一站用过的固件接口写起。

```bash
cd ~/cppos-lab/mine
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-11 --target check
nano kernel/device/rv64/cpu.hpp
```

请您找到 `enum class Service`，在打印一个字符的 `kPutChar` 后面加上 `kGetChar`。咱们保留原来定时器和关机的编号，改完您对照一下。

```cpp
enum class Service : uint32_t {
    kPutChar  = 1,
    kGetChar  = 2,
    kShutdown = 8,
    kTime     = 0x54494d45,
};
```

接着咱们打开 `kernel/drivers/console.hpp`，把 `long ReadConsole();` 声明在文件的末尾。请您再打开同目录的 `console.cpp`，把下面的函数写在 `Shutdown` 的右花括号后面。

```cpp
long ReadConsole() {
    return rv64::Firmware(rv64::Service::kGetChar);
}
```

只读一个字节怎么还用上了 `long`？请您看传统 SBI 里编号为 `0x02` 的 Console Getchar。读成功了，咱们拿到的就是那个字节，失败了才返回 `-1`。假如笔者把零留给后一种情形，您真送来了一个值为零的字节，咱们该把它算在哪一头？所以返回值还得容得下字节取值范围以外的那个 `-1`。<RefLink :id="1" preview="SBI v3.0 第 5.1.3 节规定读取成功返回字节，失败返回 -1。" />

您还记得第八站咱们给 `Wait` 留的那个 `-1` 吗？父进程拿到它就知道自己等错了。可在咱们这次实验里，您还没按键的时候，固件也会给咱们一个 `-1`。咱们光看这个数可分不出这次为什么没读到字节。要是让用户程序反复进内核去问有没有新的输入，您才离开键盘几秒钟，处理器就不知道在用户态和内核之间往返多少回了。

笔者希望用户只调一次 `Read()`，等拿到了一个字节再从函数里出来。咱们把发起调用的进程暂时停下来，等到有了输入再让它接着跑，这就是这里说的阻塞读。至于内核问固件用的 `ReadConsole()`，它问完当时有没有字就回来了。

::: warning
咱们实验用的两版 OpenSBI 都还提供传统的串口服务，不过 RISC-V 已经把它列为弃用。您换固件时得确认它还支持这个服务。咱们的内核还分不出是设备一直没输入还是固件始终不给字符，光看光标不动可判断不了原因。
:::

## 让用户程序停在 Read 里面

请您打开 `kernel/abi/syscall.hpp`，把 `kRead = 11,` 添到 `Call` 的 `kSave = 10,` 和 `kInvalid` 之间。刚才明明填的是 2，怎么到这儿又变成 11 了？咱们给用户程序编的系统调用号是 11，而内核找固件取字符用的是 `Service` 里的 2。

请您在 `user/runtime/runtime.hpp` 的 `Write` 声明后面添上 `long Read();`。再在同目录的 `runtime.cpp` 里面，紧挨着 `Write` 函数的下方写上这个函数。

```cpp
long Read() {
    return rv64::Invoke(Call::kRead);
}
```

上回咱们用 `Load` 读文件，既要交代缓冲区的地址，还得告诉内核这块地方有多大。您看这次只交了个调用号，读出来的字节放到哪儿去呢？还记得咱们从 `GetPid()` 取进程编号用的 `a0` 吗？一个字节当然也放得下。咱们省去了检查用户缓冲区的麻烦，不过您要敲个 `hello`，光读完它的五个字母就得进五次内核了。

请您打开 `kernel/process/process.hpp`，在 `State` 的 `kZombie,` 后面加上 `kReading,`。咱们还得让 `Kernel` 能来问进程表里有没有等着读串口的进程，所以请把 `[[nodiscard]] Process* reader();` 声明在 `Processes` 的公开成员 `entries()` 下面，可别写到 `private:` 里去了。

还有个地方笔者想提醒您。咱们在 `kernel/fs/files.cpp` 里写的 `ShowTasks` 直接拿状态值当下标去查名字。要是只添了枚举值，等 `ps` 真遇到了正在读的进程，就该读到数组外头了。请您给 `kStates` 的末尾也添上 `reading`。

```cpp
    constexpr const char* kStates[] = {"free", "ready", "running", "waiting", "zombie", "reading"};
```

您可能想拿现成的 `kWaiting` 来用。咱们到 `Processes::finish` 里看一眼，父进程等的可是某个孩子的退出码，所以孩子结束时还得对一遍 `waiting_for`。要是连串口输入也能叫醒这样的父进程，您敲的 `K` 万一交给了正在等 `cat` 的父进程，它可就当 `cat` 返回了 75。

## 一个系统调用，分两次做完

咱们打开 `kernel/core/dispatch.cpp`，在 `Kernel::system_call` 的 `case Call::kInvalid:` 之前插入下面这几行，原来的 `kSave` 分支要保留末尾的 `return`。

```cpp
    case Call::kRead:
        caller.state = State::kReading;
        return;
```

这就返回了？您看看这个 `return` 回到了哪儿。咱们还在内核的 `run_slice` 里，不过 `caller` 已经从 `kRunning` 变成了 `kReading`，外面的 `while` 到这里就结束了。这一趟咱们不会再进 `RunUser`。等下一回恢复用户寄存器的时候，因为进 `switch` 之前已经给 `caller.context.pc` 加过四了，处理器就能从 `ecall` 后面的指令接着跑。

那咱们怎么把余下的一半补上？请您到 `kernel/process/process.cpp`，紧接着 `Processes::next()` 的定义，写上刚才声明的 `reader()`。

```cpp
Process* Processes::reader() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[(cursor_ + i) % slots_.size()];
        if (slot.state == State::kReading) {
            return &slot;
        }
    }
    return nullptr;
}
```

跟 `next` 很像吧？不过您找找看，哪一句改了 `cursor_`？咱们只是借轮转调度的起点往后看一圈。就算找到了读串口的进程，连字节都还没拿到怎么能让它运行呢？只要进程表和游标都没变过，您连问两次找出来的也是同一个进程。

请您在 `kernel/core/dispatch.hpp` 的 `run_slice` 声明下方添上 `void poll_console();`。咱们再回到 `dispatch.cpp`，在 `Kernel::run` 的前面补上它的实现。

```cpp
void Kernel::poll_console() {
    if (auto* reader = tasks_.reader()) {
        const long kByte = ReadConsole();
        if (kByte >= 0) {
            reader->context.args.first = kByte;
            reader->state              = State::kReady;
        }
    }
}
```

请您顺着外面的 `if` 往里读。没人等着读的时候，咱们连固件都不问。要是提前拿走了一个字节，咱们往哪儿存呢？找到了等着读的进程也得看里面那个 `if`。固件给的是 `-1`，咱们就让进程留在 `kReading`。等取到了字节，咱们才往这个进程保存的 `a0` 里填返回值，把它的状态改回就绪。

咱们这回没读着，什么时候再问呢？笔者打算把 `poll_console` 放在调度循环的开头。等咱们转回来，要是 `reader()` 还能给咱们找到等着读的进程，咱们就再问一回固件。咱们把这样反复主动去问的做法叫作轮询。您看 `poll_console` 一趟至多取一个字节，也只交给 `reader()` 找到的那个进程。

## 没有就绪进程，也不能急着关机了

您还记得 `Kernel::run` 里面的 `while (auto* current = tasks_.next())` 吗？假如咱们只启动了一个 `parent`，偏偏它又在等您敲键盘，`next` 当然找不到就绪的进程。原来的循环到这儿就退出了，接下来检查进程有没有收完的时候，留在表里的 `kReading` 就会惹出一句 `unreaped process`。咱们还没来得及敲字呢。

请您把 `dispatch.cpp` 里面的 `Kernel::run` 换成下面这样。开头挂程序和末尾检查页数的代码都跟上回一样，咱们动的是中间挑进程的循环。

```cpp
void Kernel::run(const char* initial) {
    mount_programs();
    Require(
        tasks_.spawn(process::kNoParent, files_.find(initial), initial, "") == process::kInitPid,
        "initial process");
    for (;;) {
        poll_console();
        if (auto* current = tasks_.next()) {
            run_slice(*current);
        } else if (tasks_.reader()) {
            StartSlice();
            rv64::WaitForInterrupt();
        } else {
            break;
        }
    }
    for (const auto& slot : tasks_.entries()) {
        Require(slot.state == State::kFree, "unreaped process");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked frames");
    Print("all processes reaped, free pages: ");
    Decimal(Pages::self().available());
    Print("\n");
}
```

请您在纸上替 `parent` 走一趟。它刚调了 `Read`，咱们在循环开头问串口也没问着要读的字。`next()` 找不到能运行的进程，偏偏 `reader()` 还找得到 `parent`。这时候咱们就用第九站的 `StartSlice` 给计时器定个将来的时刻，接下来的 `wfi` 就给了处理器停下来等一等的机会。

您一直不按键，处理器就要一直等下去吗？咱们刚才给定时器定了时间，到点了它的中断请求就能唤醒处理器。所以哪怕您一个字都没敲，咱们也有机会再去问一回固件。咱们可没给串口写中断处理函数。

咱们在[第九站看主管态的中断开关](../ch09-preempt/03-interrupt.md)时，特地没开 `sstatus.SIE`。那这里怎么等得到中断呢？请您留意 RISC-V 对 `wfi` 的说明。处理器恢复了执行，不见得就进了主管态的中断入口。只要相应的中断源开着，它的请求一旦到了就能唤醒处理器，哪怕咱们还关着全局开关。何况 `wfi` 也允许实现成一条什么都不做的指令，所以咱们从 `wfi` 后面接着跑的时候，还得回到循环头去问一遍串口有没有送来新的字节。<RefLink :id="2" preview="WFI 的唤醒条件与全局中断使能的关系，以及允许按空操作实现的情形。" />

要是还有别的进程能跑呢？咱们就进 `run_slice` 去跑它。等它主动让出了处理器或者用完了时间片，咱们再回到循环头问串口。您要是觉得一个进程调了阻塞的 `Read`，整个电脑就什么都干不了了，等会儿咱们正好试一试。

## 只敲一个 K 试试

咱们要把 `parent` 留给后面做对照，笔者打算在实验副本里临时换掉它。请您回到 Ubuntu 终端，碰到已经用过的实验目录就另换个名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/one-key && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/one-key/
cd ~/cppos-lab/lab/one-key
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/diagnostics/parent.cpp
```

等您确认 `pwd` 打印的路径以 `lab/one-key` 结尾，就把副本的 `parent.cpp` 整个换成下面的程序。咱们手里的 `kByte` 只有一个字节，所以用 `Write` 明说只写一个。要是您把它的地址交给 `Print`，哪儿还有结尾的零供它去找呢？

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("key> ");
    const long kInput = Read();
    if (kInput < 0) {
        return 1;
    }
    const char kByte = static_cast<char>(kInput);
    Print("got: ");
    Write(&kByte, 1);
    Print("\n");
    return 0;
}
```

咱们这回在副本里新建 `build-12`。如果您一直自己指定固件，请您在配置命令末尾加上 `-DCPPOS_SBI=`，等号后面填固件的绝对路径。等咱们回到 `mine` 或是再建别的副本，您头一次配置新目录时也得填一回。用默认固件的朋友就跟笔者这样写。

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

您等到 `"key> "` 再敲 `K`。这会儿咱们还没写回显，也就是把刚敲进去的字再显示一遍，所以笔者这里 `K` 只出现在 `got:` 后面。

```text
key> got: K
all processes reaped, free pages: 256
```

要是您一直等不到字，请确认焦点还在运行 QEMU 的终端，`cmake/qemu.cmake` 里用的仍是 `-serial stdio -monitor none`。因为咱们把模拟串口接在了当前进程的标准输入输出上，您在另一个 Ubuntu 窗口里敲字可送不过来。想中断实验的话，您可以在运行 `run` 的终端按 `Ctrl+C`。<RefLink :id="3" preview="QEMU 把串口绑定到标准输入输出的选项。" />

## 咱们还没按键，能不能跑个 ps？

刚才咱们只让 `parent` 等了几秒钟。笔者要是在 `Read` 里写个循环不停地问固件，等有字了才返回，您照样能看到 `got: K`。那怎么知道咱们真的把处理器让给了别的进程？

请您留在 `lab/one-key`，给刚才的 `parent.cpp` 再加一个孩子。咱们挑上两站写过的 `ps`，正好能让它把父进程的状态也打出来。请把从 `Main` 的开头到 `const long kInput = Read();` 的部分换成下面这样，后面读到字节的判断和打印都留着。

```cpp
int Main([[maybe_unused]] const char* args) {
    const long kChild = Spawn("ps");
    if (kChild < 0) { return 1; }
    Print("key> \n");
    const long kInput = Read();
```

最后咱们还要把函数末尾的 `return 0;` 换成 `return Wait(kChild) == 0 ? 0 : 1;`，免得让 `ps` 打印完了却没人收结果。请您留意这回 `Wait` 写在读完以后。要是把它放到了 `Read` 前面，`ps` 看到的就该是正在等孩子的父进程了。

这回咱们直接启动 QEMU，刚才给 CMake 的路径可不会跟着过来。您要是自己指定了固件，请把 `-bios` 后面的 `default` 换成同一个固件的绝对路径。

```bash
cd ~/cppos-lab/lab/one-key
cmake --build build-12 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-12/kernel.elf
```

笔者这里用了[第九站做对照时的计时方式](../ch09-preempt/04-round-robin.md)，希望从 `Spawn` 到 `Read` 的几句能在同一个时间片里完成。这回您别一看见 `key>` 就敲，咱们等到 `2 running ps` 出来以后再敲 `K`。

```text
key>
pid state name
1 reading parent
2 running ps
got: K
all processes reaped, free pages: 256
```

您看 `1 reading parent` 下面的一行，`ps` 已经拿到了处理器。要是内核还在 `Read` 的分支里忙着问串口，咱们没敲字怎么就看见进程表了呢？

咱们再往下想一想，`ps` 打完表就退出了，可这时 `parent` 还在等您按键。因为父进程的 `Wait` 还没执行，咱们得把孩子的退出码暂时留在表里。等您敲了 `K`，`parent` 拿到了字节才会跑到末尾的 `Wait`，把孩子的结果收走。

如果您按键早了，串口里已经留了个字符，`poll_console` 可能立刻就把字交出去了，那您就未必能在表里看到 `reading`。请您重新启动一次，这回咱们等进程表出来再按键。要单独试原来那个只读一个字的版本，您把副本的 `parent.cpp` 恢复成上面第一个完整程序就行。

请您敲 `cd ~/cppos-lab/mine` 回原工程，咱们不用带回副本里的改动。刚才您要是敲错了一个字，恐怕还没摸到退格键程序就拿着错字退出了。下一篇咱们[把字留到按下回车再交出去](./02-line.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="SBI v3.0: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Wait for Interrupt" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
<ReferenceItem :id="3" author="QEMU Project" title="System Emulation: Invocation" url="https://www.qemu.org/docs/master/system/invocation.html" />
</ReferenceCard>

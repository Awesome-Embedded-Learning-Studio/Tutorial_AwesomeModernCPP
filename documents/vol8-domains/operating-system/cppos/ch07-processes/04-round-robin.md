---
title: "轮到谁了？换上它的寄存器和页表"
description: "在主机上试出轮转的查找范围，再把两个循环接到 RunUser，观察切换时保存了哪一份现场。"
chapter: 7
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

# 轮到谁了？换上它的寄存器和页表

咱们在[上回的试验](./03-yield.md)里让 A 主动停了下来，停完了还特意把它改回了 `kReady`。现在您想请 B 运行，可您打开表一看，A 排在 B 的前头，两个都就绪了。那咱们跟找空位的时候一样，从头找一条就绪的记录，找到了就运行，会怎么样？

笔者倒希望这回能从第二条找起。要不然 A 每回都痛痛快快地让了，咱们每回一看第一条，怎么又是您啊？

## 咱们下回从哪儿找？

请您在 WSL 的 Ubuntu 终端里敲下面两行。咱们把 `next()` 写在上次刚写完的 `Processes::spawn` 下面。

```bash
cd ~/cppos-lab/mine
nano kernel/process/process.cpp
```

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

咱们在 `Processes` 里留了一个 `cursor_`，它的初值是 0。请您在纸上写个 0，再用手指指着数组里的第 0 项。执行了 `auto& slot = slots_[cursor_]` 以后，咱们管手指下面的记录叫 `slot`。现在您把纸上的数字改成 1，手指跟着挪了没有？没有，`slot` 引用的还是第 0 项。只要它已经就绪了，咱们就把它改成运行，把它的地址交回去。下回再来才看纸上记下的 1。

要是您把更新 `cursor_` 那句话挪到了 `if` 后头，找到 A 的时候 `return` 就把咱们带出函数去了，哪还有机会更新它？所以这一步笔者宁可写在检查状态的前面。咱们保留下来的是下一回从哪儿开始找，碰到了空位也一样往前走。

您或许还想问，既然咱们手里已经有个循环变量 `i`，干嘛又要 `cursor_`？咱们拿 B 停下来的时候试试。上次看的是下标 1，所以下一回得从 2 开始。后面空了六项，咱们得看完 2 到 7。等您再往前挪一步，8 除以表长 8 的余数刚好是 0，您又回到了头一项。到了这里，咱们这回才检查了第七个位置呀！下次调用 `next()` 从哪儿找是 `cursor_` 记着的，而 `i` 只管咱们这回已经看过几项。

## 拿上回的两个进程来回选

还记得咱们用来读两份用户栈的 `twins.cpp` 吗？笔者想把后面读栈的循环换掉，看看连续选五回各选中了谁。您可以另存一个副本再改，下面也列出了完整的试验，免得上回您给它添了别的打印，这回找不着地方。

```bash
cd ~/cppos-lab/mine
nano ~/cppos-lab/lab/round.cpp
```

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{in}, {});
    if (bytes.empty()) return 2;
    Image image{.data = bytes.data(), .size = bytes.size()};
    Processes tasks;
    std::printf("bad: %ld\n", tasks.spawn({}, "hello", ""));
    if (tasks.spawn(image, "hello", "A") != 1) return 3;
    if (tasks.spawn(image, "hello", "B") != 2) return 4;
    for (int i = 0; i < 5; ++i) {
        auto* p = tasks.next();
        if (!p) return 6;
        std::printf("%ld ", p->pid);
        p->state = State::kReady;
    }
    std::puts("");
}
```

您看 `p->state = State::kReady`，它只模仿上回 `Yield` 改状态的那一步。这里咱们还在 Ubuntu 上跑 C++23，没去执行 RV64 的 `ecall`。您要是删掉这句，`next()` 选中的进程就会一直留在 `kRunning`。咱们的真实内核不会让还在运行的进程就这么留在表里，等会儿您看内外两层循环就知道为什么了。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/round.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/round
~/cppos-lab/lab/round build-07/kernel-programs/hello.elf
```

```text
bad: -1
1 2 1 2 1
```

哪怕您开了新终端，只要 `build-07` 下面的 `hello.elf` 还在就不用再配置。要是 `echo $?` 给了 2，您回到[装载试验](./02-spawn.md)开头，用写明了头文件目录的命令把 `kernel_app_hello` 再构建一次。这里别手滑拿了 `build-07/kernel.elf`，咱们要装的可是用户程序。

笔者倒觉得下面这一回更值得您跑。请您找到创建 B 的一整行，开头加上 `//` 就能把含有 `"B"` 的那行注释掉了。咱们重新敲上面编译和运行的命令。您猜，A 让出了一回处理器以后，还找得到自己吗？

```text
bad: -1
1 1 1 1 1
```

您看，第一次选了下标 0，所以第二次从下标 1 出发。咱们要把 1 到 7 的空位全看一遍，第八次才又看到了下标 0。要是您觉得不应该选到自己，把上界写成了 `slots_.size() - 1`，这个程序就提前返回 6 了。可这会儿 A 的确还想接着干活，既然没有别的进程能运行，咱们让它接着干就是了。

请您把创建 B 的那一行恢复，把循环里从 `if (!p)` 到改状态的几行换成下面的写法，其余的都留着。咱们有意把原来只负责选人的 `next()` 用错一次，看看它到底保证了什么。

```cpp
if (!p) { std::puts("none"); return 0; }
std::printf("%ld ", p->pid);
if (i == 0) p->state = State::kReady;
```

您只留一次 `printf` 就好。笔者重编以后，拿到这么一行：

```text
1 2 1 none
```

咱们头一回选了 1 号，又把它改回了就绪。第二回选了 2 号，咱们却把它留在了运行状态。第三回 1 号也停在了运行状态，随后 `next()` 找了一圈，居然谁也找不着了。您可别以为这就是两个进程都结束了，咱们根本没让谁退出呀！这回只是拿一张表模拟，连着两次问 `next()` 才能弄出两项同时在运行的怪事。真正接到单核内核里的时候，得等当前的进程结束或者主动让出来，咱们才可以去选下一位。

请您把 `round.cpp` 里刚换过的三行改回去。咱们每次选完都要把进程改回就绪，等您重新编译运行以后，看看五个编号是不是又排成了 `1 2 1 2 1`：

```cpp
if (!p) return 6;
std::printf("%ld ", p->pid);
p->state = State::kReady;
```

## 进了一回内核，咱们就得换一个进程吗？

您打开 `kernel/core/dispatch.cpp`，接着上回的 `system_call` 往下写。咱们在外面再套一层循环，笔者把内层写在了前面。为方便您核对右花括号的位置，下面两段都是完整的成员函数，第二个函数末尾的检查咱们等写完回收再添。

```cpp
void Kernel::run_slice(Process& current) {
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}
```

咱们选了 A 以后就进了 `run_slice`，这里的 `current` 一直到函数返回都指着 A。即便 `RunUser` 回来了，您也别急着出去找 B。咱们得看看进内核的原因，只有用户态的 `ecall` 才交给 `system_call`。用户要是问了自己的编号，咱们给它填好，回来一看 `current.state` 还是原来的 `kRunning`，所以还得拿同一个 `current` 再进用户态。它要是写了两次，咱们就这么来回再走两趟。

那什么时候走出这个 `while` 呢？您回头看上回写的 `kYield` 分支，刚好把状态改成了 `kReady`。等 `system_call` 返回的时候，咱们再跟 `kRunning` 一比，这回不相等了，`run_slice` 也就跟着返回了。外面等着它的是下面几行：

```cpp
void Kernel::run(const char* initial) {
    const auto kImage = find_image(initial);
    Require(tasks_.spawn(kImage, initial, "A") == process::kInitPid, "first worker");
    Require(tasks_.spawn(kImage, initial, "B") > process::kInitPid, "second worker");
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
}
```

您看这回咱们只查了一次名字。两个 `spawn` 都成功了，咱们才会第一次问 `next()`。要是用户程序在问进程号的地方就停下来了，您就沿着刚才内层的 `while` 走。要是原来该让出来的地方却还在接着执行，您看看 `system_call` 有没有真的改到表里的那一项，尤其别把 `Process&` 当成了一份临时记录来改。

您在下图里按“下一步”，到了“A 调用 Yield”咱们就停一下。您看看两个进程各是什么状态，再猜猜下一步会选中谁？图里略去了不会换人的 `Write` 和 `GetPid`，您现在看见的是每一步完成以后的表，和处理器用了多长时间没有关系。

<CpposTaskWalk scene="yield" />

等您走到“B 调用 Yield”的时候，A 和 B 又都就绪了，跟刚创建完两个进程的时候一模一样。可咱们这一回选中 A，为什么它没再说一次 `running`？

## 选中的是表里那条记录，处理器怎么知道？

咱们回到 `run_slice` 的内层循环。笔者觉得挺有意思，头一回让 A 运行和后来让它接着跑用的居然是同一句：

```cpp
const auto kTrap = RunUser(&current.context, current.space.satp());
```

您只看 `pc` 就能找到差别了。头一回 `pc` 是装载器从 ELF 入口填进去的。等 A 让出了处理器，`pc` 已经让咱们改到了 `ecall` 后面。咱们没有再调一次 `LoadUser`，原来留下的现场还在原处。

您现在翻开 `kernel/device/rv64/trap.S`，从 `from_user` 的头一行往下看。咱们从用户态回来，从 `sscratch` 取出原来留好的 `Context` 地址，通用寄存器的值就往这里存。等咱们把 `sepc` 也记进去了，才把 `satp` 的值改成 0。您接着会看到 `sfence.vma`，再往下咱们取回内核栈指针，回到刚才的 C++ 代码。等咱们在内核里挑 B 的时候，处理器已经不用 A 的页表了。

您再往上翻到 `RunUser`。下回传进来的是 B 的 `Context` 和它自己的 `satp`，咱们把 B 的 `pc` 写到 `sepc`，用 B 的页表打开地址翻译。您看，紧跟着又是刚才的 `sfence.vma`。这里咱们没有靠不同的地址空间编号区分旧的翻译结果，光是改写 `satp` 并不保证处理器会丢掉以前缓存的地址翻译。您想想上回两个数值相等的 `sp`，万一还沿用 A 的翻译结果，B 往栈里写东西可就写到别人那儿去了。<RefLink :id="1" preview="写 satp 本身不保证旧的地址翻译缓存失效，规范另行定义了 SFENCE.VMA。" />

等寄存器也从 B 的记录里装好了，咱们执行 `sret`，处理器才沿着刚写进去的 `sepc` 去跑用户程序。您要是以前看过 xv6，可能会找一段专门从 A 的内核栈切换到 B 的内核栈的汇编。咱们这回处理完一次请求就从 C++ 函数返回，没有给每个进程留一条执行到一半的内核调用链。您对照着看就好，别把另一套内核里的切换函数直接搬过来。<RefLink :id="2" preview="xv6 的线程切换还涉及每个进程的内核线程和调度器线程。" />

## 咱们切了几回，又进了几回内核？

笔者想给您留个动手的地方。等第七站最后一篇把 `worker` 跑起来了，咱们就在[回收实验](./06-reap.md)新建的副本里做。眼下您不用把调试输出写进 `mine`。请您往上翻到 `Kernel::run` 的外层 `while`，如果只在调用 `run_slice(*current)` 的地方加几句打印，咱们能看到每个进程的每一次系统调用吗？

您不妨在纸上列一下要填的数字。头一回选中 A 和 B 的时候，它们的 `pc` 应该拿到哪儿的地址？等 A 主动让了一回，B 也让了一回，咱们重新选到它们，两个 `pc` 又会不会相等？上回您已经见过两个进程的栈指针相等了，这里的指令地址要是也相等，是不是就没法分清它俩了？

等副本准备好了，请您进入副本并打开 `kernel/core/dispatch.cpp`。咱们只替换 `Kernel::run` 里的 `while`，循环后面的回收检查还留着。笔者用咱们已经写过的 `Decimal` 打印，您注意这回地址是十进制。

```cpp
while (auto* current = tasks_.next()) {
    Print("select ");
    Decimal(current->pid);
    Print(" pc=");
    Decimal(current->context.pc);
    Print("\n");
    run_slice(*current);
}
```

咱们在副本里运行普通内核：

```bash
cmake --build build-07 --target run
```

```text
select 1 pc=65536
A: running
select 2 pc=65536
B: running
select 1 pc=65692
A: resumed
select 2 pc=65692
B: resumed
all processes reaped, free pages: 256
```

咱们就拿第一行和第五行比。头一回 1 号的起点是 65536，下一回它到了 65692。请您让 Bash 把两个地址换成十六进制：

```bash
printf '0x%x\n' 65536 65692
```

您拿换出来的 `0x10000` 和 `0x1009c` 到下一篇的反汇编里找，就知道咱们有没有重新从头跑了。要是您得到的地址和笔者不同，请拿自己编出来的同一份 `worker.elf` 去对。

头两次选中的地址相等倒是好懂，毕竟咱们装进去的就是同一份程序。那后两次呢？两个进程走到了同一处让出处理器的地方，咱们给它们留下了数值相同的下一条指令地址。可是您看两次后面打的字母，还是原来各自拿着的字母。您要拿 `pc` 的数值去认进程，头两次就认错了，咱们还是得去看表里的编号。

您再数一下串口里的 `select`，咱们总共选了四回。可 A 为了写出第一行，光是 `Print` 就调用了两回，更不用说问进程号和让出处理器了。咱们把每次进内核时的调用号也打出来，看看哪一次请求写了哪几个字。

请您把外层循环改回原来的样子，循环体里只剩下调用 `run_slice` 的一句。咱们再到 `run_slice` 里面，等 `Require` 确认了是用户态的 `ecall`，就把下面几行插在 `system_call(current)` 的前面。笔者故意没让内核的输出换行，您保存以后再用刚才的 `run` 命令跑一回。

```cpp
Print("[");
Decimal(current.pid);
Print(":");
Decimal(static_cast<uintptr_t>(current.context.args.call));
Print("]");
```

```text
[1:2][1:0]A[1:0]: running
[1:3][2:2][2:0]B[2:0]: running
[2:3][1:2][1:0]A[1:0]: resumed
[1:1][2:2][2:0]B[2:0]: resumed
[2:1]all processes reaped, free pages: 256
```

您顺着方括号里冒号左边的数字读，第一行的进程号一直都是 1。咱们进了三回内核。开头的 `[1:2]` 是 A 在问编号，紧接着的 `[1:0]` 写出了字母 A。您看咱们还没来得及打冒号，内核就把下一次 `Write` 的调用号也打出来了。后面的 `: running` 是第二次 `Write` 写的。明明咱们从 `RunUser` 回到了内核三回，外面的 `next` 却一次都没再调用。要是您把每一次系统调用都当成换了一次进程，这一行就很难解释了。

那第二行怎么还是从 1 开始呢？您看看右边新出现的 3，原来是 A 主动让出了处理器。紧跟着的 `[2:2]` 才是 B 在问自己的编号。到了第三行，咱们看到 `[2:3]` 后面跟的是 `[1:2]`，A 回来后也问了一次。要是您正奇怪 A 怎么没有再调一遍 `Yield`，上回咱们给 `pc` 加的 4 这会儿已经用上了。

您再找找第四行的 `[1:1]`，左边的 1 说的是进程号，右边的 1 却在说它要退出了。咱们现在还没写退出时归还地址空间的那两句。等您把它们接好，B 也退出了，才能在末尾看到内核自己打印出来的空闲页数。

咱们添的数字把用户的问候隔开了，原来的串口测试不一定能通过。等您做完这两次打印试验，确认终端还在 `lab` 下的内核副本里，再从 `mine` 取回原来的 `dispatch.cpp`：

```bash
cp ~/cppos-lab/mine/kernel/core/dispatch.cpp kernel/core/
```

::: warning 要是 A 一直不肯让呢？
您就算把 `next` 写得再仔细，只要 A 一直在用户态算它自己的东西，咱们也没机会去调用它。哪怕 A 反复进了内核请求打印，每次办完了还保持运行，咱们也出不去内层的循环。眼下还没有定时器到点就替它做决定的代码，所以能不能轮到 B 还得看 A 肯不肯让出处理器。咱们把这样的调度办法叫作协作式调度。
:::

眼下咱们在 `mine` 里写好了两层循环，沿用原来的汇编就行。接下来咱们去写[会主动让出来的 worker](./05-worker.md)，看看两次问进程号的间隙，编译器把第一次拿到的进程号放哪儿了。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sepc, satp and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="2" author="MIT 6.1810" title="Lecture 11: Thread switching" url="https://pdos.csail.mit.edu/6.828/2023/lec/l-threads.txt" />
</ReferenceCard>

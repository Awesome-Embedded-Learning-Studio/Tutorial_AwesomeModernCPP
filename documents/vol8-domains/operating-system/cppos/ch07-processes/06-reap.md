---
title: "两个进程都退出了，咱们的 256 页呢？"
description: "从用户程序返回一路跟到页表回收，检查两份内核的串口次序，再故意漏还页、改错进程号。"
chapter: 7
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

# 两个进程都退出了，咱们的 256 页呢？

[上回](./05-worker.md)咱们跟着 `worker` 跑到了 `return 0`，外面的 `Exit` 接过这个零交给了内核。笔者现在倒想偷一回懒，反正咱们早就让 `Space` 自己管页表了，进程结束的时候只把状态改成 `kFree`，等 `Space` 析构的时候让它自己还页行不行？

您别急着回答，咱们翻回 `kernel/process/process.hpp`，看看八个 `Space` 对象究竟放在哪儿了。第六站咱们用的是 `run_image` 里面的局部变量，等函数返回的时候它也就跟着销毁了。现在咱们把它装进了进程表，管着整张表的是外面的 `Kernel`。您给 `state` 赋了个值，旁边那个 `space` 可还好好地活着呢。

## 让 A 退出，别等着 B 一起还页

假设 A 退出的时候 B 还有好长一段计算没做完，您等到 `Kernel` 都不用了才把 A 的页还回去，中间咱们要是想再装一个程序，页池里说不定就差那么几页。笔者希望 A 一退出，页池立刻多出一批能用的页。咱们在 WSL 的 Ubuntu 里继续写前面那个 C++23 工程：

```bash
cd ~/cppos-lab/mine
nano kernel/process/process.cpp
```

请您在 `Processes::next` 的右花括号后面补上 `finish`。函数体里总共就写了两句，咱们待会儿还特意要把第一句去掉试试看。

```cpp
void Processes::finish(Process& caller) {
    caller.space.reset();
    caller.state = State::kFree;
}
```

您要是对这个 `reset` 没什么印象了，咱们就从 `Space::reset()` 往里找一层。原来管着根页表的 `root_` 是个 `std::unique_ptr`，用的是咱们自己写的删除器。现在咱们叫它把指针置空，原来的指针只要不为空，就会交给咱们写的删除器去处理。咱们不用等整个 `Space` 对象销毁，照样可以在这儿结束它对这棵树的管理。<RefLink :id="1" preview="unique_ptr::reset 会用保存的删除器处理原来非空的指针。" />

这里还得分清楚咱们打算还掉什么。请您打开 `kernel/memory/space.cpp`，找到删除器的实现，也就是咱们写的 `Space::ReleaseTree::operator()`。咱们碰到下级页表就递归往下走，碰到用户的叶子项才把它指的用户页还掉，等咱们走完当前页表再把它也还掉。您别忘了每个进程的页表里还有内核的映射，指向的都是同一份内核代码和数据。A 退出的时候，您总不能把 B 还得用的内核也一块儿还了呀。

::: warning 处理器还在用这张页表吗？
咱们能在这里调用 `reset`，是因为咱们已经从 `RunUser` 回来了。您翻到 `trap.S` 的 `from_user`，能找到 `csrw satp, zero` 和跟着它的 `sfence.vma`。咱们用的是单核机器，等咱们回到 C++ 办理退出，处理器已经不靠刚才那棵树翻译地址了。要是您还在用某一张表，就把组成它的页还给别人去改，往后的地址翻译可就没法保证了。<RefLink :id="2" preview="RISC-V 对地址翻译的切换和同步有独立要求。" />
:::

您再看看第二句，咱们只把状态改成空闲，原来的 `pid`、`name` 和整份 `context` 都没清零。那以后看见一条记录的 `pid` 等于 1，能说 1 号还活着吗？您得看进程表中对应的状态。下一个成功装好的进程会把记录整个换掉，而在这以前，`next()` 只认就绪的记录，当然也就不会拿旧的寄存器去运行了。

## 什么时候可以放心关机？

请您打开 `kernel/core/dispatch.cpp`，找到咱们在第四篇写的 `Kernel::run`。这里的 `while` 每选中一个进程都要跑一回，咱们得等它选不到进程了才检查。笔者把完整的函数列在这里，您只要在循环的右花括号后面补上余下的几句就好。

```cpp
void Kernel::run(const char* initial) {
    const auto kImage = find_image(initial);
    Require(tasks_.spawn(kImage, initial, "A") == process::kInitPid, "first worker");
    Require(tasks_.spawn(kImage, initial, "B") > process::kInitPid, "second worker");
    while (auto* current = tasks_.next()) {
        run_slice(*current);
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

还记得您在 Ubuntu 上故意留下两个 `kRunning`，结果拿到了 `none` 吗？咱们走出 `while` 只知道没有就绪项，得再问一遍每条记录是不是空闲的。哪怕八条记录全都空出来了，刚才笔者想偷懒的那一行要是真没写，咱们还得看页池才知道。您留意末尾的 `Decimal`，它打的是刚读出来的可用页数，咱们没有把数字 256 当成字符串的一部分写进去。

接下来您敲 `nano boot/kernel.cpp`。这回原来 `run_image` 的事情已经分别交给装载器和内核了，您把旧的函数连同那些用不上的头文件一起换成下面这一小段。咱们还是从 `KernelMain` 进来，等 `run` 做完了刚才的检查返回以后，咱们才请固件关机。

```cpp
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Kernel{}.run("worker");
    Shutdown();
}
```

这下咱们可以看串口了。您重开了终端也没关系，下面从头指定了一遍交叉编译用的头文件目录。眼下咱们只跑普通内核，连上第七站的测试是后面的事情。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-07 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-07 --target run
```

笔者这边 OpenSBI 的开机信息里有这么一行：

```text
Platform HART Count         : 1
```

您往下翻到最后就能看见咱们自己的几行了：

```text
A: running
B: running
A: resumed
B: resumed
all processes reaped, free pages: 256
```

要是您看到了 `panic: first worker`，咱们连第一次创建的检查都没过，还没到调用 `Yield` 的时候。请您打开这次生成的汇编文件：

```bash
nano build-07/kernel-programs/images.S
```

您搜一下 `name_worker`，再对照 `KernelMain` 传的名字，别把文件的 `.elf` 后缀也加上去了。退出了编辑器，咱们还可以查查最终的内核。笔者找到了下面三个标号，您那边的地址可以不同：

```bash
llvm-nm -n build-07/kernel.elf | grep _worker
```

```text
0000000080202c6e r name_worker
0000000080202c75 r data_worker
0000000080203fe5 r end_worker
```

您要是看到了 `A: resumed` 才看到 `B: running`，咱们倒是把同一个 `worker` 装了两回。笔者回到 `kYield` 分支，试着拿掉了下面这句，得到的恰好就是这个次序：

```cpp
caller.state = State::kReady;
```

因为 A 虽然进了内核，`run_slice` 一看它的状态，还在运行呀，于是咱们又回了 A。等 A 退出了，才轮到 B 打它的第一声招呼。

请您对着下图走到第三步“A 调用 Yield”。图里的 A 已经从运行改回了就绪，可刚才出错的版本里 A 还在运行。要是您也遇到了同样的次序，回头看看 `kYield` 改到的是不是调用者自己的记录。

<CpposTaskWalk scene="yield" />

## 让测试替咱们看次序

上次咱们的启动测试还在找 `hello from user`。您要是此刻直接跑 `check`，就算眼前的五行都对，脚本也找不到原来约好的问候语了。这里咱们用参考目录里的进程测试和测试配置。下面两条 `cp` 会替换已有的同名文件，您要是自己给旧测试添了东西，就别直接复制了，请您用 `diff -u` 对照着合并。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch07-processes"
cp "$ref/test/process.cpp" test/
cp "$ref/test/CMakeLists.txt" "$ref/test/boot.cmake" test/
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-07 -G Ninja -DBUILD_TESTING=ON \
  -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-07 --target check
tail -n 5 build-07/kernel.elf.serial.log
tail -n 5 build-07/kernel_ubsan.elf.serial.log
```

您在 Linux 上跑，前面应该还有咱们原来的 `host.pages`、`host.space` 和 `host.elf`。笔者用 CTest 4.5.2 跑出来的后半段是这样的：

```text
    Start 4: host.process
4/6 Test #4: host.process .....................   Passed    0.01 sec
    Start 5: rv64.kernel
5/6 Test #5: rv64.kernel ......................   Passed    0.10 sec
    Start 6: rv64.kernel_ubsan
6/6 Test #6: rv64.kernel_ubsan ................   Passed    0.09 sec

100% tests passed out of 6
```

如果您用的是 Ubuntu 的 CMake 3.28.3，咱们要找的还是刚才的六项，只是末尾的汇总行会写成这样：

```text
100% tests passed, 0 tests failed out of 6
```

您翻开 `test/CMakeLists.txt` 可能会奇怪，咱们明明跑的是 `worker`，怎么给 `host_process` 加的依赖却是 `kernel_app_hello`？请您看 `test/process.cpp` 里的 `main`，它读的是 `argv[1]` 指定的 ELF。咱们在 Linux 上做的还是前面做过的装载试验，借一份现成的 `hello.elf` 就够了。四项本机测试里只有 `host.process` 要传 `hello.elf` 的路径，另外三项您都可以单独构建和运行，不必等咱们编出用户程序来。

您再往上翻到 `rollback`，它把整池的页都借光了才试着创建一个进程。咱们每失败一回就还回一页，再用同一个进程表的空位重试。这样咱们连装载到中途用光了页的情形也能试到。每一回失败的时候，咱们都要核对空闲页数有没有少，还得确认 `next()` 选不到一个只装了一半的进程。等终于装成了，咱们还得拿到 1 号。

真的让 `worker` 跑起来的是后两项。您在 `test/boot.cmake` 里能找到 `expected`，每找到一段约好的文字，测试就只拿它后面的输出继续找。假如 A 太早说了 `resumed`，等咱们找完 `B: running`，后面就找不到本来该出现的 `A: resumed` 了。咱们查的是输出的次序，您夹在中间的调试输出未必会让测试失败。要是程序没完没了地跑，脚本还给 QEMU 设了 20 秒的限时，您也可以在手动 `run` 时按 `Ctrl+C` 停下。<RefLink :id="3" preview="CMake 的 execute_process 可以限制子进程运行时间，超时时会在结果变量里报告。" />

## 亲眼看看是哪一回把页还了

咱们已经有了能跑的工程，下面故意改坏的试验就另外找个地方做。您在 Bash 里敲下面几行，`mktemp` 每回都会替咱们新建一个目录。笔者只把源码和配置放进去，不带旧的构建目录。您记一下 `echo` 打印的路径，换了终端就得用这个路径重新进入副本了。

副本里的 `build-07` 也是新建的。您要是手动指定了 OpenSBI，别忘了在配置命令末尾加上 `-DCPPOS_SBI=`，等号后面仍然填固件文件的绝对路径。一直用 `default` 的话，您不用改下面的命令。

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab
trial=$(mktemp -d "$HOME/cppos-lab/lab/process-XXXXXX")
echo "$trial"
cp -R CMakeLists.txt base boot cmake kernel scripts test user "$trial/"
cd "$trial"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-07 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
nano kernel/core/dispatch.cpp
```

请您找到 `kExit` 分支。咱们要在调用 `finish` 的前后各数一回空闲页，所以只把调用它的那一行换成下面这几句，前面的 `Require` 和后面的 `return` 都留着。这里咱们从内核直接打数字，没再绕到用户程序的 `Write` 里面。

```cpp
Decimal(Pages::self().available());
tasks_.finish(caller);
Print(" -> ");
Decimal(Pages::self().available());
Print("\n");
```

您保存以后在副本里运行普通内核，笔者拿到的是下面这几行：

```bash
cmake --build build-07 --target run
```

```text
A: running
B: running
A: resumed
236 -> 246
B: resumed
246 -> 256
all processes reaped, free pages: 256
```

您看，A 已经说完了第二句话，B 的 `resumed` 还没出来，页池就多出了十页。这才是笔者想查的时机。具体多几页还要看您装进去的 ELF，以及咱们给它映射了多少页。您不用把十页写到 `finish` 里，顺着各自的页表树回收就是了。

现在咱们把副本的 `dispatch.cpp` 恢复。请您用 `pwd` 确认还在 `lab` 下的副本里，再从刚才跑通的工程里取回这个文件。

```bash
pwd
cp ~/cppos-lab/mine/kernel/core/dispatch.cpp kernel/core/
```

接下来咱们打开副本里的进程表实现：

```bash
nano kernel/process/process.cpp
```

找到了 `finish`，请您暂时注释掉 `caller.space.reset()`，只留下改状态的那一句。咱们保存退出以后再跑一回：

```bash
cmake --build build-07 --target run
```

```text
A: running
B: running
A: resumed
B: resumed
panic: leaked frames
```

您看，要是咱们把检查挪到 `Kernel{}.run` 返回以后才做，让临时的 `Kernel` 对象连同进程表一起析构，反而可能看不到这个问题了。现在咱们在 `run` 里面检查，才知道进程明明都结束了，它们用过的页却还没回到页池里。

## 进程号会跟着空位一起还回来吗？

咱们回头看看[创建进程](./02-spawn.md)时用过的 `full.cpp`。上回表里已经挤了八个进程，第九次创建失败了。您要是跳过了那个试验，现在得回去把当时的小程序补好。笔者想从里面拿走头一个进程，再装一个新的进去，看看它会不会用上刚才空出来的位置。这里咱们回到 `mine` 编译主机试验，所以刚才副本里漏写的 `reset` 不会妨碍咱们。

您如果还在实验副本里，可以敲 `trial=$PWD` 把它的绝对路径记下来，待会儿咱们用 `cd "$trial"` 回去。您新开终端的话，就把刚才 `echo` 打印出来的实际路径填给 `trial`。咱们回到 `mine` 看看准备复制的小程序：

```bash
cd ~/cppos-lab/mine
nano ~/cppos-lab/lab/full.cpp
```

请您看看循环还是不是从 0 开始试九次，里面创建进程的是下面这句吗？如果您上回试过空名字，可别忘了把 `"hello"` 填回去。空名字过不了 `named` 的检查，咱们连第一个要退出的进程都选不到。

```cpp
const long pid = tasks.spawn(image, "hello", "A");
```

您保存退出，按第二篇的命令重编运行，确认前八次拿到了 1 到 8 号，到了第九次才失败。第二站咱们还留着检查整页清零的 `reuse.cpp`，所以这回另取个名字，别把它盖掉了：

```bash
cp ~/cppos-lab/lab/full.cpp ~/cppos-lab/lab/process-reuse.cpp
nano ~/cppos-lab/lab/process-reuse.cpp
```

您把下面的代码接在原来的九次创建循环后面，仍旧放在 `main` 末尾的右花括号里面。咱们把退出前的编号另外存在 `old` 里面，等会儿您看原来那个位置，就知道为什么不能只留个 `Process*` 了。

```cpp
    auto* p = tasks.next();
    if (!p) return 3;
    const long old = p->pid;
    tasks.finish(*p);
    std::printf("finished=%ld free=%zu state-free=%d satp=%#lx\n", old,
                Pages::self().available(), p->state == State::kFree, p->space.satp());
    const long fresh = tasks.spawn(image, "again", "Z");
    std::printf("new=%ld slot0=%ld free=%zu\n", fresh, tasks.entries()[0].pid,
                Pages::self().available());
    while (auto* current = tasks.next()) {
        std::printf("%ld ", current->pid);
        tasks.finish(*current);
    }
    std::printf("free=%zu\n", Pages::self().available());
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/process-reuse.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/process-reuse
~/cppos-lab/lab/process-reuse build-07/kernel-programs/hello.elf
```

咱们上次看过的开头几行就略过去了。笔者这边从创建失败的那一行起，后面是这样的：

```text
pid=-1 free=176
finished=1 free=186 state-free=1 satp=0
new=9 slot0=9 free=176
2 3 4 5 6 7 8 9 free=256
```

您看 1 号刚退出来，咱们把 `satp()` 查到的值也打了一遍。它已经回到了 0，空位也有了。咱们趁这时候再装一次，拿到的是 9 号。上回第九次调用虽然失败了，但咱们没把编号用掉。新来的正好填进下标 0，原来的指针还指着数组里的这个位置，您要是再去读 `p->pid`，读到的可就成了新来的进程号。您要留下退出者的编号，就得趁原来的位置还没给人家用的时候，把想留下的东西另外存好。

最后一行笔者还故意把每次选中的编号都打印出来。您可能觉得 9 号在下标 0，理应排在最前面呀。可咱们刚才为了拿到 1 号，已经调过一次 `next()` 了，所以这一回得从下标 1 开始找。于是新来的 9 号排到了 8 号后面。到这里咱们才把所有进程都结束掉了。您看末尾的 `free=256`，同一个位置用了两回也没少还一页。

咱们接下来还要用刚才那个内核副本。您在终端里敲 `cd "$trial"` 以后用 `pwd` 确认，路径末尾得是 `lab/process-` 开头的实验目录。要是变量没了，请您用前面记下来的路径直接进入副本，可别在 `mine` 里改坏了正式工程。

## 给上次那个总回答 1 的内核补个试验

咱们还在同一个副本里。请您从 `mine` 取回原来的 `process.cpp`，把还页的那句补回来，再打开分派系统调用的文件：

```bash
cp ~/cppos-lab/mine/kernel/process/process.cpp kernel/process/
nano kernel/core/dispatch.cpp
```

请您搜 `case Call::kGetPid:`，只把紧跟着的赋值换成下面这句，别动给进程发编号的 `spawn`：

```cpp
args.first = 1;
```

咱们保存退出，让原来的测试查查这个总回答 1 的内核：

```bash
cmake --build build-07 --target check
```

咱们前面已经见过，这么改了六项照样能通过。这回请您打开副本里的用户程序：

```bash
nano user/diagnostics/worker.cpp
```

咱们紧跟在打印 `running` 的那一句后面，加上这次启动次序专用的判断：

```cpp
if (args[0] == 'B' && kPid != 2) {
    return 1;
}
```

咱们再跑一回普通内核，您这回看不到 A 回来打招呼了。笔者这里停在了这几行：

```bash
cmake --build build-07 --target run
```

```text
A: running
B: running
panic: worker failed
```

因为 B 打完 `running` 就查出了不对，咱们在内核里处理它的退出码时，`Require` 的条件不成立，直接关机了。您暂时保留 `worker` 里刚加的判断。咱们回到副本的 `kernel/core/dispatch.cpp`，把 `kGetPid` 分支里的赋值改回去：

```cpp
args.first = caller.pid;
```

咱们再跑一回 `run`，A 能接着说完了吗？咱们这回改回来的只有内核的回答，B 也确实收到了 2。您要是还想调换创建顺序，特意给 B 写的判断也得拿掉。

咱们接第八站用的是原来的 `mine`。您仍然在副本里的话，就让副本的两个文件也恢复到实验前的样子，咱们再回 `mine` 跑一次测试。您要是不小心改了 `mine`，可别反过来拿试验用的副本覆盖它，请您照着[系统调用](./03-yield.md)、[正常的 worker](./05-worker.md) 和本篇开头的 `finish` 逐处改回来。

```bash
pwd
cp ~/cppos-lab/mine/kernel/core/dispatch.cpp kernel/core/
cp ~/cppos-lab/mine/user/diagnostics/worker.cpp user/diagnostics/
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-07 --target check
tail -n 5 build-07/kernel.elf.serial.log
```

您再看一回正式工程的串口，把 A 和 B 轮流打印的四行往上对照，最后还得有内核自己打的这一行：

```text
all processes reaped, free pages: 256
```

您可别见到六项全过就关掉窗口，咱们刚试过固定回答 1 也能全过。请您再看一眼 `dispatch.cpp`，确认 `kGetPid` 交回的是 `caller.pid`，`kYield` 也把状态改回了 `kReady`。至于咱们在 `process.cpp` 里写的 `finish`，还页和标为空闲的两句都得留着。

这回笔者让内核看见退出码不对就关机，拿来查错倒省事了。可是您在 Ubuntu 上跑个程序，哪怕它返回了 1，总不能让整个 Ubuntu 一块儿退出吧？要是咱们自己写一个程序去启动另一个程序，等它办完了再把返回的那个数拿过来，`finish` 里还能不能当场把位置让给别人？咱们到下一站试试[怎么等一个程序结束](../ch08-wait/index.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="std::unique_ptr::reset" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/reset.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sepc, satp and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="3" author="CMake" title="execute_process" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>

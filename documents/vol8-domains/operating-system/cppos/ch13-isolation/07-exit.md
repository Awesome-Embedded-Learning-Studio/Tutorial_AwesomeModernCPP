---
title: "同样敲 exit，怎么一回又有提示符，一回就关机了？"
description: "在外层和内层 Shell 各跑一次 check，数清等待中的父进程，再从最后一次 exit 追到 init 退出、页池归还和固件关机。"
chapter: 13
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同样敲 exit，怎么一回又有提示符，一回就关机了？

您在 `cppos>` 后面敲过 `shell` 吗？从第十二站写好 Shell 到现在，咱们见得最多的恐怕就是 `init` 里面的 `Spawn("shell")`。可上回咱们在 `ls` 里面也看到了 `shell`，跟能按名字启动的 `hello` 并排放着。那咱们在 Shell 里面再叫一个 Shell 出来，应该也行吧？

笔者这么一敲，串口上只多了一个一模一样的提示符。更有意思的是，接下来笔者敲了一个 `exit`，又多了一个提示符。要是把中间运行的程序都略掉，您能从这几行里面看出哪个 Shell 正在等着咱们吗？

```text
cppos> shell
cppos> exit
cppos>
```

咱们把上回写好的 `check` 和第十站写的 `ps` 都请出来。笔者想请您在里外两层各看一回进程表，等到里面的 Shell 跑完了，咱们再看看外面还有谁没退。

## 外面还能放五个孩子，里面只剩四个了

请您在 WSL 的 Ubuntu 24.04 里回到 `mine`，检查自己是在用上回补完 `check` 的工程。要是您重新开了终端，下面重新导出了一遍 Clang 和裸机 C++23 头文件的路径。咱们仍旧用自己的 `build-13`，参考工程里的代码不用重新编译。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-13 -G Ninja -DBUILD_TESTING=ON
cmake --build build-13 --target run
```

请您在刚开机的 `cppos>` 后面依次敲 `ls`、`check`、`shell`。等新的提示符出现，咱们再敲 `ps` 和 `check`。笔者这里还没敲过 `exit`，终端上已经有下面这些内容了：

```text
cppos> ls
busy cat check fault hello init ls mark mem ps shell test write sample
cppos> check
child slots: 5
check: ok
cppos> shell
cppos> ps
pid state name
1 waiting init
2 waiting shell
42 waiting shell
43 running ps
cppos> check
child slots: 4
check: ok
```

您看目录那一行，`shell` 明明只出现了一次。可到了进程表里，叫 `shell` 的有 2 号和 42 号两个进程，而且怎么两个都在等呀？咱们让 2 号启动了 42 号，2 号就停在了 `Wait(42)` 里。刚才咱们敲进去的 `ps` 是 42 号读到的，等它把 `ps` 启动了，也就轮到它自己在 `Wait(43)` 里面等了。再往上您还能找到 1 号 `init`，它从头到尾等的都是直接由它创建的 2 号。

您可能会说，明明笔者让您只敲了几条命令，怎么编号都用到 43 了？咱们数一遍。开机的 `init` 和外层 Shell 用了 1 和 2，`ls` 拿了 3，头一个 `check` 拿了 4。它一口气创建的五个孩子用到 9，额外试的那次 `Spawn` 失败了。您看 `Processes::spawn` 返回的 `kPublished ? next_pid_++ : -1`，只有新进程确实放进了表里，才会用掉 `next_pid_` 里的编号。所以接下来三十二次重复使用空位，拿到的编号从 10 排到 41。于是咱们下一次敲 `shell`，新进程就拿了 42。

刚才 `ps` 打印自己的时候有四个进程。等 `ps` 退出了，咱们改敲 `check`，进程表里多出来的仍旧是内层 Shell，另一个位置从 `ps` 换给了 `check`。您从进程表的八个位置里扣掉 `init`、两个 Shell 和 `check` 自己，正好还剩四个位置给它的孩子。上回咱们要是在 `ChildBatch::run()` 里要求非得凑齐五个孩子，这回就见不到底下的 `check: ok` 了。

您再想想，要是咱们把 `child slots: 4` 看成页池只够启动四个进程，那可又把两种东西弄混了。父进程没取走的退出结果也会占一个进程表的位置，即使地址空间已经还了。咱们在这个实验里特意改变了进程表里常驻的进程数，底下还要回到外面再查一次剩余的页。

## 请您只敲一次 exit

咱们就在刚才的提示符后面敲 `exit`。下一个 `cppos>` 出来了，请您依次敲 `ps` 和 `mem`。笔者把这几行接在刚才的记录后面：

```text
cppos> exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
81 running ps
cppos> mem
free pages: 226
```

您看，42 号不见了，留下来的还是原来的 2 号。咱们顺便把 81 也验算一次。里面那回 `ps` 拿的是 43，接着 `check` 拿了 44，四个孩子分到了 45 到 48。再创建三十二个孩子就到了 80。中间的 `exit` 是 Shell 自己执行的，没拿走咱们下回跑 `ps` 用的 81。要是您中间还多敲过几个命令，就别拿笔者的 81 当标准了，咱们关心的是哪个编号还在，哪个编号已经消失了。

刚才打印 `free pages: 226` 的时候，`ps` 已经退出了，咱们正在运行的程序换成了 `mem`。您还记得[第十站给页表数过的页](../ch10-ramfs/06-mem.md)吗？那时候咱们算的是 `parent` 和 `mem`，这回要算的却是 `init`、外层 Shell 和 `mem`。笔者这次编出来的程序合起来用掉了三十页，所以还能拿到 226。换了编译器或者给 Shell 多加了数据，您得按自己的程序头来算。关机时必须把页还干净的要求可没变。

## 到底哪个函数返回了零

咱们还留在最外面一层。请您现在再敲一次 `exit`。这一次笔者读到的是：

```text
cppos> exit
all processes reaped, free pages: 256
```

现在可以回到 Ubuntu 里看源码了。咱们从用户程序的 `Main` 一直找到当初写的 `Shutdown`。您可以用下面几条命令把有关的代码找出来，省得在编辑器里来回翻了。

```bash
cd ~/cppos-lab/mine
grep -nE 'matches\("exit"\)|!execute|cppos> ' user/system/shell.cpp
grep -nE 'Spawn|Wait|kStatus|restarting' user/system/init.cpp
grep -nE 'Exit|Main|Shutdown|run\(' boot/user.cpp boot/kernel.cpp
grep -nE 'poll_console|tasks_.reader|unreaped|leaked|all processes' kernel/core/dispatch.cpp
```

请您在 `Shell::execute` 里找到判断命令名的那句 `command.matches("exit")`。咱们敲的正好是 `exit`，接着就走到了 `return false;`。这个 `false` 交给谁了呢？

您再到 `Shell::run` 里找 `if (!execute())`。咱们刚才拿到的是 `false`，加上前面的 `!` 就进了这个分支，`run` 直接返回了零，当然也就没再读下一行。您找不到启动 `exit` 程序的代码，更找不到咱们向内核请求关机的地方。等 `Main` 把这个零交给了 `UserStart`，才有了启动代码里的 `Exit(0)`。内层外层走的都是这一段。

差别得等咱们在 `Processes::finish` 里面找父进程才出来。内层退出的时候，等它的是外层的 `Shell::run_child`。父亲收到的是零，您连 `exit 0` 都看不到。等它回到了原来那次 `execute()`，外层的 `Shell::run` 又把提示符打印出来了。您在内层看到的最后一个 `cppos>` 和退出来看到的头一个 `cppos>`，其实出自两次不同的 `Shell::run`。

等外层也退出了，收到零的又成了 `init`。咱们把 `user/system/init.cpp` 里第十二站留下的这个判断再看一回，您不用修改它：

```cpp
const long kStatus = Wait(kPid);
if (kStatus <= 0) {
    return kStatus < 0 ? 1 : 0;
}
Print("init: restarting shell\n");
```

这回咱们拿到的 `kStatus` 正好是零，所以 `init` 自己也返回零。要是等到了一个正数，咱们才会看到重启消息，接着回到循环的开头再建一个 Shell。如果连 `Wait` 自己都失败了，`init` 返回的就是 1，咱们在内核里检查初始进程结果的 `Require` 就要报错了。

现在咱们再往下走到 `Kernel::run`。您别忘了第十二站多加的 `reader()`。没有就绪进程的时候，也可能只是 Shell 在等您敲下一个字，咱们还得让处理器等下次中断。刚才最外层的 Shell 和 `init` 都退出了，既没有等输入的进程，也没有准备运行的进程，咱们才会走到 `break`。

退出循环以后就能关机了吗？笔者在这里还留了两句 `Require`。咱们得逐个检查进程表里的位置是不是都回到了 `kFree`，再看看 `Pages::self().available()` 有没有回到原来的 256。您要是有哪一个孩子没收回来，或是少还了一页，那就看不到底下报出 256 的那行字了。

最后请您打开 `boot/kernel.cpp`，跟第一站的 `KernelMain` 比一比。咱们写了这么久，`KernelMain` 的函数体里居然还是只有两行代码。当初咱们打印完 `cppos: supervisor online` 就调用了 `Shutdown()`，现在得等 `Kernel{}.run("init")` 返回了，咱们才调用 `Shutdown()` 向固件请求关机。刚才您在用户态敲的 `exit`，到了 Shell 的 `execute()` 那里就已经处理完了。

## 留一个每回都走进去再退出来的测试

请您打开 `test/boot.cmake`。上回咱们在 `write ninth x` 后面加了一句 `step(check ...)`。从刚加的这句到最后的 `step(exit ...)`，咱们把整段换成下面这样。原来 `step(shell)` 后面那两次 `hello` 和 `cat probe` 换成了内层的 `check`，外层还要保留读 `probe` 的检查。

```cmake
step(check "child slots: 5" "check: ok")
step("cat probe" "keep\n")
step(shell)
step(check "child slots: 4" "check: ok")
step(exit)
step(mem "free pages:")
step(exit "all processes reaped, free pages: 256")
```

咱们写的 `step(exit)` 没有要求它自己打印什么，怎么知道退出以后还能接着敲命令呢？您看后面还有 `step(mem ...)`，`test/console.cmake` 得从日志里等到又多出了一个 `"cppos> "`，才肯把咱们要跑的 `mem` 送进去。如果内层一退就关了机，它就等不到新的提示符了。至于接着读命令的究竟是哪一个 Shell，咱们还得靠刚才手工运行的 `ps` 来认。

您还可以看 `execute_process` 里面的两个 `COMMAND`。CMake 会把前一个进程的标准输出连到后一个的标准输入，发送脚本才有机会等到提示符出现了再把下一行送给 QEMU。咱们还要用 `RESULTS_VARIABLE` 同时检查两边的退出结果，光看最后一个进程可就漏掉了发送脚本。<RefLink :id="1" preview="CMake execute_process 的管道和多个返回值。" />

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target check
tail -n 14 build-13/kernel.elf.serial.log
tail -n 14 build-13/kernel_ubsan.elf.serial.log
```

笔者这里六项本地测试和两项 QEMU 启动测试都通过了。底下摘的是普通内核串口记录的末尾，您还可以看看带检查的内核最后归还了多少页。咱们这回是脚本在敲命令，所以它没像刚才手工操作那样在中间多问两回 `ps`。

```text
cppos> check
child slots: 5
check: ok
cppos> cat probe
keep
cppos> shell
cppos> check
child slots: 4
check: ok
cppos> exit
cppos> mem
free pages: 226
cppos> exit
all processes reaped, free pages: 256
```

::: warning
如果您在内层仍然读到 5，咱们就用 `run` 重新开机。等您敲过了 `shell`，马上用 `ps` 看看表里的 Shell 是不是有两个。要是只见到了 `exit 37` 却没有数量，咱们还得确认 `check` 后面没带参数，否则它走的就是孩子的分支了。

要是两次 `exit` 后面都出现了新提示符，您可以再运行一次 `ps` 数数是不是多进了一层。要是自动测试超时了，请您重新构建再试，别拿没写完的旧日志当成新一回的结果。
:::

## 回到卷一那个 hello

咱们在[项目导读](../index.md)里留了一个问题。您在终端里运行了 `./hello`，程序只打印了一句 `Hello, C++!`，底下又能敲命令了。写 `hello.cpp` 的时候，咱们究竟在哪儿让它把提示符打回来的呢？

现在您可以到 `user/commands/hello.cpp` 里找，反正笔者没在那里写。咱们在 cppos 里把 `hello` 打印的字改成了 `hello from user`，可底下的 `cppos>` 还得请外面等着它的 Shell 来打。哪怕咱们把 `hello` 换成一个连 `Main` 都没能正常返回的 `fault`，只要内核把孩子的结果送回去，等 `Wait` 返回了，Shell 照样可以接着读您敲的下一行。

您要是现在再敲一回 `cmake --build build-13 --target run`，就在开机的第一个 `cppos>` 后面敲一句 `hello` 吧。等下面重新出现了提示符，咱们从第一站写到这里的代码就已经来回走了一趟了。至于您最后一次敲 `exit` 以后，为什么又能在 Ubuntu 里敲命令了，您看看现在那个提示符，还是咱们写的 `cppos>` 吗？

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Kitware" title="CMake execute_process" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>

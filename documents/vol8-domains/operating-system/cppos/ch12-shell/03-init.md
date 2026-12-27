---
title: "开机的头一个程序，为什么不直接跑 shell？"
description: "用 init 启动并等待 shell，故意让编号 2 返回 1，比较重启、正常退出和根本没能启动时的串口记录。"
chapter: 12
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 开机的头一个程序，为什么不直接跑 shell？

咱们已经[能把一行字编辑好了](./02-line.md)，运行用户程序的 `Kernel::run` 也是现成的。要是笔者想一开机就请您敲命令，最省事儿的办法大概就是把 `Kernel{}.run("parent")` 改成 `Kernel{}.run("shell")`。

可您还记得原来 `parent` 检查退出码的事吗？只要有一回检查没过，`parent` 的 `Main` 就返回 1，紧接着咱们就能看到 `panic: initial process failed`。咱们刚动手写 Shell，要是笔者在 `Main` 里也用 `return 1;` 报个错，整个系统也得跟着停下来吗？

笔者想留一个父进程来启动 `shell`，等孩子交回了退出码再决定怎么办。要是您自己要求退出，父进程也就跟着正常退出了。要是 `shell` 报了个错就结束，咱们再给它一次机会。您在有些系统里会看到开机后有个编号为 1 的 `init`，咱们也借用这个名字。

## 咱们把上一站那个 parent 缩小一点

请您在 WSL 的 Ubuntu 终端里回到 `mine`。上篇写行编辑器的时候咱们已经配好了 `build-12`，这回咱们在 `user/commands` 旁边新建一个 `user/system` 目录。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
mkdir -p user/system
nano user/system/init.cpp
```

咱们的 `init` 跟 `hello` 一样，也是个普通的 C++23 用户程序。请您把下面的内容写进新文件。笔者在这里连 `kernel` 目录的头文件都没包含，原来的用户函数就够用了。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    for (;;) {
        const long kPid = Spawn("shell");
        if (kPid < 0) {
            Print("init: cannot start shell\n");
            return 1;
        }
        const long kStatus = Wait(kPid);
        if (kStatus <= 0) {
            return kStatus < 0 ? 1 : 0;
        }
        Print("init: restarting shell\n");
    }
}
```

您把 `for (;;)` 暂时挡住看，前面这几行跟第十一站的 `run_child` 有什么不同？原来咱们写成了 `kPid > 0 && Wait(kPid) == expected`，对了就接着试下一个程序，错了就告诉 `parent` 检查没通过。如今咱们还要决定该不该重启，光拿个 `bool` 怎么知道究竟是哪一步出了错？

比如 `Spawn` 已经把一个正的编号交给咱们，`Wait` 也确实等到了退出码 1。咱们知道孩子已经结束了，连结果都收回来了。所以您看 `Print` 后面并没有 `return`，咱们要回到循环头再调一次 `Spawn`，让新建的进程从程序开头重新来过。

可要是 `Spawn` 一上来就给了个负数，这时连要等的孩子都没有。假如是笔者把名字拼错了，您再让它从头查一百回，内存目录里也找不到拼错的名字呀。所以咱们当场报出 `cannot start shell`，由 `init` 自己把 1 交给它的调用者。等会儿咱们专门试一次这个分支。

还有个负数是 `Wait` 返回的。咱们在第八站已经见过，孩子的退出码取低八位，能交到父进程手里的是 0 到 255。您要是拿到了 `-1`，那表示等孩子的操作本身失败了。笔者在这里让 `init` 返回 1，因为上一个孩子的结果都没弄明白，咱们怎么知道还有没有别的 `shell` 在读串口呢？

最后请您把零代进 `kStatus <= 0`，再看看里面的三目运算符。零当然不小于零，所以 `Main` 返回零。等咱们以后敲了 `exit`，`init` 就是从这里返回的。要是笔者把 `kStatus <= 0` 写成了 `kStatus < 0`，您哪怕好好地退出，下一行也会告诉您 `init: restarting shell`。

## 写一个只肯失败一回的 shell

咱们还没写命令循环，倒是正好可以试试 `init`。笔者想让 `shell` 一上来就把进程表打印出来，接着故意返回一个非零的退出码。可要是每次都这么做，新的 `shell` 也会失败，`init` 就没完没了地打印重启消息了。有没有什么数，在程序每次启动时都不一样呢？

请您回忆一下 `Processes::spawn`。进程表里的空位可以重复用，可咱们每成功创建一个进程就把 `next_pid_` 加一。现在开机的头一个进程是 `init`，拿走了编号 1，咱们紧接着建的 `shell` 就能拿到编号 2。要是它交回了一个错误码，再建出来的就该是 3 了。那咱们只让编号 2 返回 1 不就行了？

请您新建 `user/system/shell.cpp`，暂时只写下面的几行。到了[下一篇写提示符](./04-prompt.md)，咱们再把它换成肯读键盘的程序。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Ps();
    return GetPid() == 2 ? 1 : 0;
}
```

请您留意 `Ps()` 开头大写的 `P`。咱们调的是 `user/runtime/runtime.cpp` 里面的用户函数，由它发起系统调用请内核打印当前的进程表。要是笔者写成了 `Spawn("ps")`，那就又多建了一个进程，后面的编号也要变。何况咱们想看到的是 `shell` 自己在运行时的进程表。

## 编进去了，开机怎么找到它？

请您打开 `cmake/rv64.cmake`，在 `cppos_image` 里找到上回列用户程序的 `foreach`。这次把开头的清单换成下面这样，紧跟着的 `get_filename_component` 和下面生成映像的部分都保留。

```cmake
    foreach(source IN ITEMS
            user/diagnostics/busy.cpp
            user/commands/cat.cpp
            user/commands/hello.cpp
            user/system/init.cpp
            user/commands/ls.cpp
            user/diagnostics/mark.cpp
            user/commands/mem.cpp
            user/commands/ps.cpp
            user/system/shell.cpp
            user/diagnostics/test.cpp
            user/commands/write.cpp)
```

原来排在里面的 `parent.cpp` 和 `worker.cpp` 呢？您不用删自己写的文件。咱们把名字从清单里拿掉就够了，构建脚本不会再把它们编进本次内核的程序目录。您要是对着参考工程看，里面已经没有原来的父子程序了。倒是第九站的 `busy` 和 `mark` 还得保留，因为咱们以后还要亲手敲 `test` 让它们再跑一回。

请您再打开 `boot/kernel.cpp`。这个文件里咱们只改一个名字，换完以后连同头文件一起是这样的。

```cpp
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Kernel{}.run("init");
    Shutdown();
}
```

咱们怎么把 `init` 写了两遍？请您跟着 `Kernel::run` 往里走。开头的 `mount_programs()` 把构建脚本列好的映像挂到内存目录里，此时 `init` 跟 `hello` 一样都只是目录里的程序。接下来的 `files_.find(initial)` 才拿 `KernelMain` 传进来的名字去查。咱们要求查出来的程序能启动，拿回的编号还得是 `process::kInitPid`。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target kernel
grep '^name_' build-12/kernel-programs/images.S
cmake --build build-12 --target run
```

前面的 `grep` 能让您看到 `name_init` 和 `name_shell`，原来的 `name_parent` 应该已经不见了。您在 `kernel-programs` 里倒是可能还看得见 `parent.elf`。因为咱们一直用同一个构建目录，上回留下的文件未必会跟着清掉。要确认这回挂进了什么，得看生成的 `images.S` 里还引了谁。

笔者把测试用的 `shell` 放进去以后，串口末尾是这样的。您还不用敲任何东西，它就自己退出了。

```text
pid state name
1 waiting init
2 running shell
init: restarting shell
pid state name
1 waiting init
3 running shell
all processes reaped, free pages: 256
```

## 编号 2 跑到哪里去了？

咱们看到头一行 `1 waiting init`，就知道 `init` 已经在等孩子了。`shell` 调 `Ps` 的时候正好自己在运行，所以接下来是 `2 running shell`。您去 `boot/user.cpp` 看一眼，`UserStart` 里面的 `Exit(Main(args))` 会把这个 1 交给内核。您可别把退出码 1 跟进程编号 1 看成了一回事，这时退出的恰恰是编号 2。

咱们顺着内核的 `finish` 往下看。父进程等的编号对上了，所以内核把 1 写回父进程保存的 `a0`，再把父进程改回就绪的状态。此时孩子用的地址空间已经归还，原来的表项也空出来了。要等父进程又拿到了处理器，`Wait` 才能带着孩子交回的 1 返回。所以咱们在两张进程表中间看到了一句 `init: restarting shell`。

您再看第二张表。`init` 还是原来的编号 1，`shell` 却已经变成了 3。咱们没把编号 2 的 `pc` 翻回去，也没把原来的栈留给下一回接着用。内核又去目录里取了一次同名的程序，给它准备新的地址空间和寄存器，让它从 `UserStart` 的入口开始跑。笔者特地把进程表打印了两回，就是为了让您区分重新启动一个程序和第九站恢复一个没跑完的进程。

咱们还有个办法能核对。请您把临时 `shell.cpp` 末尾的 `return GetPid() == 2 ? 1 : 0;` 换成 `return 0;`，然后咱们再敲 `cmake --build build-12 --target run`。笔者这次看到的就剩下了一张表。

```text
pid state name
1 waiting init
2 running shell
all processes reaped, free pages: 256
```

这回 `init` 等到的是零，自己也就返回了零。咱们压根没创建编号 3，调度循环里既找不到就绪的进程，也找不到等串口的进程，这才轮到咱们检查进程表和页数。您要是还想试重启，就把刚才的判断恢复回来。反正下一篇咱们要换掉整个临时的 `shell.cpp`，您保留哪种写法都能接着往下做。

## 真的让 shell 当编号 1 试一回

咱们现在能让 `init` 重启 `shell` 了，笔者还想把开头那个更省事的办法跑给您看。同样是程序自己返回的 1，换到开机的头一个位置上，内核到底在哪儿决定不让它再来一遍？

请您在 `lab` 里做一份副本，别把后面要用的 `init` 改掉。目录已经用过的话，请您给实验换个名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/direct-shell && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/direct-shell/
cd ~/cppos-lab/lab/direct-shell
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano boot/kernel.cpp
nano user/system/shell.cpp
```

请您在副本的 `KernelMain` 里把启动的名字换成 `"shell"`，构建清单还用原来的。临时 `shell` 的 `Main` 仍然调 `Ps()`，不过末尾要改成 `return 1;`。这回咱们不能再用 `GetPid() == 2` 做判断，因为 `shell` 已经不是编号 2 了。

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

```text
pid state name
1 running shell
panic: initial process failed
```

咱们明明把 `init` 也编进去了，您在进程表里却看不见它。放在内存目录里面的是程序的映像，等有人把它启动了，进程表里才有它的位置。现在没有别的进程负责收取编号 1 的退出码，只剩内核自己决定怎么办了。

请您打开 `kernel/core/dispatch.cpp`，找到处理退出的 `case Call::kExit:`。咱们把刚才那两回 `shell` 的编号分别代进 `Require` 里看看。

头一回咱们让 `init` 启动 `shell`，孩子的编号 2 不等于 `process::kInitPid`，左边的条件就成立了，所以孩子返回 1 也能过检查。现在咱们让 `shell` 拿了编号 1，左边已经不成立了，右边要求的又是退出码低八位全为零。偏偏咱们给的是 1，检查就过不去了。您找找看，内核比较过程序的名字是不是 `"init"` 或者 `"shell"` 吗？它查的是进程编号。

请您敲 `cd ~/cppos-lab/mine` 回到手写工程，确认 `boot/kernel.cpp` 里启动的还是 `init`。后面的实验还得用它来报错，咱们可别在 `direct-shell` 里接着改。

## 名字拼错了，报错的会是谁？

笔者想请您拿两个容易混的错误再做个对照。咱们保留构建清单里的名字不动，只把 `user/system/init.cpp` 里的 `Spawn("shell")` 临时改成 `Spawn("shlel")`。请您再敲 `cmake --build build-12 --target run`。

```text
init: cannot start shell
panic: initial process failed
```

您看开头的 `init: cannot start shell`，能打印它就说明编号 1 已经跑起来了，只是没找到自己要启动的程序。等 `init` 交出了 1，`Kernel::system_call` 里处理 `kExit` 的检查才发现，退出的是初始进程，而且退出码不为零，接着就有了第二句话。请您把 `shlel` 改回 `shell`。

这回请您到 `boot/kernel.cpp` 去，把 `run("init")` 临时换成旧的 `run("parent")`。咱们上面已经把 `parent` 从构建清单里拿掉了。再跑同样的命令，笔者这里打出来的只有 `panic: initial process`。您注意到少了末尾的 `failed` 吗？因为连启动初始进程的检查都没过去，咱们一个用户程序也没跑起来。请您把名字恢复成 `init`，重新构建后看到最后的 256 页再往下走。

::: warning
这里咱们用正常执行 `return 1` 来试重启。要是用户程序访问了错误地址，您现在还会看到 `run_slice` 报 `unexpected user trap`，`init` 根本收不到对应的退出码。等[下一站处理用户程序的异常](../ch13-isolation/index.md)，咱们再看发生访问故障时怎么保住其他进程。您也别拿咱们这个只等自己孩子的 `init` 去推 Linux 的孤儿进程管理，两边做的事不同。<RefLink :id="1" preview="Linux waitpid 的等待、回收和孤儿进程说明。" />
:::

请您暂时用 `run`，别拿上一站的 `check` 来找 `file round-trip ok`。原来打印它的程序已经不在目录里了。下一篇咱们[让 shell 把提示符打出来](./04-prompt.md)，等命令循环写好了，才好把自动测试也换成肯给它送字的版本。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Linux man-pages" title="wait, waitpid, waitid" url="https://man7.org/linux/man-pages/man2/waitpid.2.html" />
</ReferenceCard>

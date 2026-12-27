---
title: "子进程跑完了，那个 1 去了哪儿？"
description: "让 Shell 等前台命令退出，区分启动失败、等待失败和程序自己返回的非零退出码，用嵌套 Shell 检查回收次序。"
chapter: 12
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

# 子进程跑完了，那个 1 去了哪儿？

咱们[上篇让 shell 启动了 cat](./05-command.md)。要是您刚才关机了，咱们就回到 `~/cppos-lab/mine` 再敲一次 `cmake --build build-12 --target run`。请您在 `"cppos> "` 后面试试 `cat absent`。笔者在还没写过这个文件的时候，看到的是下面几行。

```text
cppos> cat absent
cat: read failed
cppos>
```

咱们打开 `cat.cpp` 看，打印失败消息的地方明明还跟了一句 `return 1;`，可串口上连个 1 的影子也没有。笔者想把 `Wait` 的返回值也打出来。下回您再敲错一个名字，咱们光看串口就能分清是程序没启动起来，还是已经跑起来了却没办成事。

## 只写一句 Wait，原来已经做了不少事

请您敲 `exit` 回到 Ubuntu，打开手写工程里的 `user/system/shell.cpp`。上回咱们刚在 `run_child` 末尾写了一句 `Wait(kPid);`，它的返回值就丢在这里了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/system/shell.cpp
```

既然咱们没用返回值，干脆把 `Wait` 也去掉行不行？您敲了 `hello`，只要 `Spawn` 把孩子创建好了，父进程就拿到了编号。可这时孩子说不定连自己的第一条指令都还没执行。要是 `run_child` 就这么回到 `execute`，外面的 `run()` 马上又会打印 `"cppos> "`。等您准备敲下一行，孩子的 `hello from user` 才跑出来，那可就热闹了。

还有个更麻烦的地方。请您翻到 `Processes::finish`。孩子退出的时候，假如父进程还活着却没在等它的结果，咱们得把退出码存在进程表里。原来占用的页虽然已经归还，可孩子在表里的位置还标着 `kZombie`。要是 `shell` 一直不去收孩子的退出码，您敲几回短命令，进程表就有可能满了。咱们只有八个位置，`init` 和 `shell` 自己已经用了两个。

所以咱们约定一行至多启动一个直接的孩子，等它退出了才接下一行。您在 Bash 里也会遇到前台命令这个说法，平常跑一个程序得等它结束了才拿回提示符。您要是想把任务放到后台或者在任务之间来回切换，咱们现在的 Shell 还办不到。您就算在命令后面隔个空格添上 `&`，它也只会作为普通的字跟着参数过去。<RefLink :id="1" preview="Bash 手册对前台等待和异步执行的区分。" />

## 负一、零和正数，分别是谁交回来的？

请您在类的 `private:` 里面找到 `run_child` 声明，把 `static void print_status(long status);` 添在它和 `Line line_;` 的中间。再把上篇那个 `Shell::run_child` 换成下面的函数，咱们一会儿就在它前面补上打印数字的实现。

```cpp
void Shell::run_child(const Command& command) {
    const long kPid = Spawn(command.name(), command.args());
    if (kPid < 0) {
        Print("unknown command or spawn failed\n");
        return;
    }
    const long kStatus = Wait(kPid);
    if (kStatus < 0) {
        Print("wait failed\n");
    } else if (kStatus > 0) {
        Print("exit ");
        print_status(kStatus);
        Print("\n");
    }
}
```

咱们不妨把 `cat lost` 代进去。目录里有个叫 `cat` 的程序，内核也给它准备好了地址空间，`Spawn` 返回的是它的编号。接着 `cat` 才去目录里找叫 `lost` 的文件。因为咱们压根没创建过这个文件，`Load` 返回了负数，`cat` 就打印了 `cat: read failed` 再返回 1。您看这个 1 是 `cat` 自己决定的，它完全可以给不同的错误安排不同的退出码。

等 `Wait` 把 1 交给咱们，孩子的结果其实已经收得好好的。您要是在这里写 `if (kStatus != 0) Print("wait failed\n");`，就把 `cat` 没找到文件的事说成了 `shell` 没能等到孩子。那要等到什么情形才真会有 `wait failed` 呢？咱们等会儿就把已经收过的结果再收一次。

您再往前看 `kPid < 0`。假如咱们敲的压根是个不存在的命令，连孩子都没建起来哪来的退出码呢？咱们当然也不会拿负的编号去等。所以笔者在这里直接 `return`，外面的 `execute` 仍会告诉 `run` 可以接着读了。

那 `kStatus == 0` 又走哪儿去了？您看整个函数里面没有一个分支给它打印东西。比如 `write` 已经把内容写进去了，咱们就让下一行提示符出现。跟上回只写一句 `Wait` 的时候一样，零也已经取过了，进程表里不会再留着这个孩子的位置。

## 咱们在用户态怎么打印一个 137？

内核的 `Decimal` 早就能打印数字了，您要是打开 `kernel/drivers/console.cpp` 往下看，它打印一个数字用的是 `Put`，接着就直接调固件的服务了。可咱们正在写用户程序，既没把内核的 `Decimal` 链进 `shell.elf`，也不能让用户程序照主管态的办法请求固件服务。倒是分出十进制数字的算法可以再用一次。

请您在类的定义下面、刚才那个 `run_child` 上面，加上完整的 `print_status`。咱们只把大于零的退出码传进来，负的错误已经在调用处处理过了。

```cpp
void Shell::print_status(long status) {
    constexpr long kRadix = 10;
    if (status >= kRadix) {
        print_status(status / kRadix);
    }
    const char kDigit = static_cast<char>('0' + (status % kRadix));
    Write(&kDigit, 1);
}
```

笔者拿 137 试一遍。咱们拿它除以十，得到的商是 13，余数是个位上的 7。要是咱们拿到余数就打印，您看到的头一个数字反倒是个位数了。所以咱们让里面的调用去打印 13，而打印 13 又得进去打印 1。这回数已经小于十了，咱们才走到 `Write`。

您现在从里往外退一层，手里留着的是 13，拿它除以十的余数就能打印 3 了。等咱们回到最外面，才轮到刚才留着的 7。<RefLink :id="2" preview="整数除法取商和余数，本文只处理正的退出码。" />

那这里为什么不直接把 7 写出去？您在[用退格改掉 `x` 的时候](./04-prompt.md)看过串口上的字节，字母 `x` 对应的是十六进制 `78`，数字字符也有自己的编码。这里咱们用 `'0'` 加上 7，写出去的才是字符 `'7'`。因为 `kDigit` 里只放了一个字符，咱们还是用 `Write` 写一个字节，没在后面另放字符串末尾的零。

::: warning
咱们给退出码留的是低八位，能交回来的数最大也只有 255，所以连同最外面的调用在内，`print_status` 最多也就进三层了。您别把这个函数原样拿去打印负数，笔者没在里面处理负号，直接对负数取余也得不到咱们想写的数字字符。
:::

## 命令没启动，进程编号会往上走吗？

请您保存以后重新开机，咱们照下面的次序敲命令。中间如果您还跑过别的程序，编号就要跟着变了。

```bash
cmake --build build-12 --target run
```

```text
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
cppos> hello
hello from user
cppos> ps
pid state name
1 waiting init
2 waiting shell
5 running ps
cppos> unknown
unknown command or spawn failed
cppos> ps
pid state name
1 waiting init
2 waiting shell
6 running ps
```

头一次 `ps` 拿到了 3，第二次就到了 5，中间那个 4 给了 `hello`。可您接下来明明也敲了一行 `unknown`，怎么再敲 `ps` 就只从 5 走到了 6？请您看 `Processes::spawn` 的末尾。只有把新进程成功放进了表里，咱们才执行 `next_pid_++`。没找到程序的那次创建连编号都没用掉。

请您别关机，咱们接着敲下面几行。`lost` 是咱们还没创建过的文件，`hello` 却是已经挂进去的程序，正好能试两种不同的错误。

```text
cppos> write
usage: write NAME TEXT
exit 1
cppos> cat lost
cat: read failed
exit 1
cppos> write hello no
write: save failed
exit 1
cppos> hello
hello from user
```

您看三行 `exit 1` 上面的解释全不一样。头一回咱们没给 `write` 传参数，它自己打了用法就返回了，根本没走到存文件的地方。`cat` 找不到要读的文件，另外一次 `write` 却是因为名字已经让程序占用了。咱们在 `shell` 里面既不认识具体的文件，也不知道调用者哪一个参数传错了，所以只把结果打印出来，细节还得由知道缘由的程序自己交代。

## 再运行一次 shell，谁去等谁？

上回咱们用 `ls` 列目录的时候，里面也有 `shell` 的名字。那您不妨直接在刚才的提示符后面敲 `shell`，进去了就用 `ps` 看一眼进程表。等您用 `exit` 退出来，咱们再敲一次 `ps` 比较一下。

```text
cppos> shell
cppos> ps
pid state name
1 waiting init
2 waiting shell
11 waiting shell
12 running ps
cppos> exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
13 running ps
cppos> exit
all processes reaped, free pages: 256
```

咱们刚才数到 6，后面报错的三回虽然退出码都不是零，但程序确实跑起来了，所以编号 7 到 9 都用过了。又有一次成功的 `hello` 拿了 10，所以里面新开的 `shell` 是 11。

您从 `12 running ps` 往上读，等着它打印进程表的是编号 11 的 `shell`，而编号 2 的 `shell` 等的是 11。最上面的 `init` 从开机起就在等编号 2。咱们刚才看见的提示符长得一模一样，其实打印它的已经换了个进程。

您头一回敲 `exit`，咱们只把编号 11 的命令循环结束了。外面的 `shell` 从 `Wait` 拿到了零，又来请您敲下一行。再看编号 13 打出来的进程表，11 已经不在了。等外层的 `shell` 也返回零，`init` 才跟着结束了，咱们这才等到了全部页都回来的那一句。

您还可以重新开机做个对照。咱们敲 `mem` 看过页数再用 `shell` 进去，到了里面再敲一回 `mem`。等您用 `exit` 退出来，咱们再敲一回 `mem` 才用 `exit` 关机。笔者这里三回 `mem` 报的空闲页数分别是 226、216 和 226。别忘了咱们每次问的时候，`mem` 自己也得用掉一些页才跑得起来呀。您那边编出来的程序大小可能不同，值得对照的是里面那层结束以后，外面再问到的数有没有回到原来的值。

## 让 shell 光创建不等待，进程表会怎么样？

刚才咱们猜过，去掉了 `Wait` 迟早会用完进程表里的空位。笔者想请您连敲几回 `ps`，看看以前退出的 `ps` 还在不在表里。咱们给实验另外开一个目录，碰到已有的目录就另起个名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/no-wait && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/no-wait/
cd ~/cppos-lab/lab/no-wait
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/system/shell.cpp
```

请您在副本的 `run_child` 里找到等孩子的那一句 `const long kStatus = Wait(kPid);`。咱们只把等号右边的 `Wait(kPid)` 暂时换成 `0`。这么一来，咱们根本就没等孩子，却当它每回都交回了零。千万别动 `init.cpp` 里面名字很像的那一句，咱们还得靠它把最后的 `shell` 收掉。

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-12/kernel.elf
```

咱们连着敲七回 `ps`，每回等进程表打印完了再敲。您注意提示符可能已经印在了进程表的表头左边，表的下方不会再单独出来一个，您直接往下敲就好。笔者把末尾几行摘在这里。

```text
cppos> pid state name
1 waiting init
2 reading shell
3 zombie ps
4 zombie ps
5 zombie ps
6 zombie ps
7 zombie ps
8 running ps
ps
unknown command or spawn failed
cppos> exit
all processes reaped, free pages: 256
```

您看 `2 reading shell`，`shell` 已经回去读下一行了，刚才启动的 `ps` 却还在打印。等编号 8 也打完退出了，咱们第七回敲 `ps` 就找不到空位了。明明上一回还启动得好好的，下一回就跟敲了个不存在的名字一样。原来进程表满了也会报 `unknown command or spawn failed`，跟上回咱们没找到名字或者没装进映像时看到的一样。

可明明表都满了，咱们怎么还能敲 `exit` 呀？因为它是上回写在 `execute` 里面的内置命令，咱们根本不需要再建一个孩子。`shell` 自己结束的时候，`finish` 还会查一遍它留下的孩子，把已经是僵尸的表项归还。您看末尾照样出来了 256 页，可咱们刚才确实半路就建不出进程了。要是您光看退出时剩多少页，发现不了中途丢掉的那些位置。

请您把副本里那个 `0` 换回 `Wait(kPid)`，咱们再敲 `cmake --build build-12 --target run` 重新开机。这回咱们连敲七次 `ps`，还会有哪一次建不出进程吗？笔者这里从 `3 running ps` 一直看到了 `9 running ps`，每张表里都找不到上一次的 `ps` 了。

这时您还在 `cppos>` 后面，咱们得再敲一次 `exit`。等您看到 `all processes reaped, free pages: 256`，回到了 Ubuntu 的提示符后面，咱们再从原工程取下一份副本。

## 真让 hello 交回一个三位数

刚才咱们写的递归，打印 1 的时候连里面那个 `if` 都没进去。笔者想请您另开一份实验副本，咱们让 `hello` 故意返回 137。这个数是咱们自己选来试打印的，跟 Linux 里面程序收到信号的解释没有关系。您要是已经建过 `shell-status`，就给副本另取个没用过的名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/shell-status && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/shell-status/
cd ~/cppos-lab/lab/shell-status
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/commands/hello.cpp
```

请您把副本里 `Main` 末尾的 `return 0;` 换成 `return 137;`，上面打印的字不改。咱们等提示符出来就敲一次 `hello`，等它跑完了再敲 `exit`。

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

```text
cppos> hello
hello from user
exit 137
cppos> exit
all processes reaped, free pages: 256
```

这里您看见两回 `exit`，头一回是咱们写的 `print_status` 配合前面的 `Print` 打出来的，第二回才是敲的命令。`hello` 交了个 137，可那是孩子的退出码，`shell` 自己还在等您敲字，`init` 当然也没有重新启动它。

请您把 `hello.cpp` 恢复成 `return 0;`。再去副本的 `shell.cpp`，找到 `run_child` 里的 `const long kStatus = Wait(kPid);`。咱们紧接着添上下面几行，拿已经收过结果的编号再问一遍。后面的判断都保留。

```cpp
    if (Wait(kPid) < 0) {
        Print("again: wait failed\n");
    }
```

```bash
cmake --build build-12 --target run
```

```text
cppos> hello
hello from user
again: wait failed
cppos> exit
all processes reaped, free pages: 256
```

咱们终于把真正的等待失败试出来了。头一回已经拿到了零，孩子的表项已经收掉，同一个编号当然没法再收一次。请您把这个临时 `if` 删掉，然后咱们敲 `cd ~/cppos-lab/mine` 回到原工程。后面还有一长串这样的命令要试，笔者不想每次都从头敲到尾，下一篇咱们就[让脚本看到提示符再敲下一行](./07-console-test.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="GNU Project" title="Bash Reference Manual: Lists of Commands" url="https://www.gnu.org/software/bash/manual/bash.html#Lists" />
<ReferenceItem :id="2" author="cppreference" title="Integer quotient and remainder" url="https://en.cppreference.com/w/cpp/numeric/math/div.html" />
</ReferenceCard>

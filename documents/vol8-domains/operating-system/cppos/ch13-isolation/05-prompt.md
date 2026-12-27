---
title: "fault 退出以后，回来的是原来那个 Shell 吗？"
description: "在同一次开机里用 ps 核对 Shell 编号，故障前写文件，故障后运行 hello 再读文件，最后把连续三次访问写进串口测试。"
chapter: 13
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

# fault 退出以后，回来的是原来那个 Shell 吗？

咱们上回费了好大一番劲，总算让 `fault` 出错以后还能接着敲命令了。笔者把末尾的几行字摘出来，请您找找里面有没有 Shell 的进程编号。

```text
fault: pid 5 cause 15 address 65536
exit 143
cppos> hello
hello from user
```

您看，5 是出错的 `fault` 的编号，143 又是它的退出码。`hello` 跑起来了，咱们当然知道有个 Shell 读到了刚才敲的命令。可假如原来的 Shell 也跟着退了，`init` 再帮咱们启动一个新的，它打印的提示符不也一模一样吗？

索性咱们在出错以前看一回进程号，等 `hello` 也退出了再看一回。笔者还想给目录里留一个临时文件。要是中途模拟器关了机，咱们不小心又开了一回，`init` 和 Shell 的编号可都能从头用起。留在内存里的那几个字却不会随着开机自己跑回来。

## 把帮助消息补上

请您打开 WSL 的 Ubuntu 24.04，回到上一回已经能连续运行三次 `fault` 的工程。咱们照旧用 Clang 编译 C++23，这回要改的是用户程序 `user/system/shell.cpp`。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/system/shell.cpp
```

请您在 `Shell::execute` 里找到 `command.matches("help")`，把这个分支里的 `Print` 改成下面这样。原来的 `exit` 分支别动，底下调用 `run_child` 的地方也不用加判断了。

```cpp
        Print(
            "help hello ps mem ls cat NAME write NAME TEXT fault [kernel|text] test check exit\n");
```

咱们把 `kernel` 和 `text` 写在方括号里，意思是您可以只敲 `fault`，也可以在它的后面挑一个参数来写。您输入的时候不要把方括号和竖线也敲进去，因为咱们的 `Command::parse` 可不负责把帮助消息的写法解释成具体命令。要是您把左方括号也写进了参数，传到 `Main` 里开头的字符就成了 `[`，上回咱们写的 `fault` 可只看开头的字符呀。

笔者故意等到 `fault` 已经能运行了才来改帮助。咱们头一回给自己写的 Shell 加命令，是不是也想到过在 `help` 的下面多写一个 `else if`？可您刚才明明还没把 `fault` 加进帮助就能运行它。`help` 打印的是一句写给人看的文字，`Spawn` 要去问的是第十站写的目录。

您再看第一篇写的 `check`，它已经能验证父子的全局变量了，所以咱们也把它的名字写进了帮助。等第六篇给它添了更多检查，这句 `Print` 就不用再改了。

## 咱们拿两个数字和一个文件作比较

请您回到 Ubuntu 运行下面的命令。笔者把发给 cppos 的内容跟串口回显放在一起，您只敲 `cppos>` 右边的字。每回等新的提示符出来了，咱们再敲下一行。

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target run
```

```text
cppos> help
help hello ps mem ls cat NAME write NAME TEXT fault [kernel|text] test check exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
cppos> write probe keep
cppos> fault
fault: pid 5 cause 13 address 0
exit 141
cppos> fault kernel
fault: pid 6 cause 13 address 2149580800
exit 141
cppos> fault text
fault: pid 7 cause 15 address 65536
exit 143
cppos> hello
hello from user
cppos> cat probe
keep
cppos> ps
pid state name
1 waiting init
2 waiting shell
10 running ps
cppos> exit
all processes reaped, free pages: 256
```

您看头一个 `ps`，咱们在它以前还敲过 `help`，怎么它拿的编号仍然是 3 呀？因为 `help` 是 Shell 自己执行的，根本没创建新的进程。到了 `write probe keep`，咱们才把 4 分给 `write`。它成功的时候连一句话也没说，底下接着出现了提示符。要是您看到了 `write: save failed`，咱们得回头查查文件为什么没存进去，后面就算读不到 `keep` 也怪不到 `fault` 头上了。

接下来的 5、6、7 都是咱们运行同一份 `fault.elf` 拿到的。您看出错的进程号不断往后走，原因号倒是只有两种。接着运行的 `hello` 拿到 8，读文件的 `cat` 拿到 9，它们都没有专门去打印自己的编号。等最后一个 `ps` 列出了自己，您就读到了 10。

这里笔者更关心的是中间的 `2 waiting shell`。咱们每成功创建一个新进程，给下个进程准备的 `next_pid_` 就加一，回收了原来的位置也不会倒过来减。要是 `init` 中途又启动了一回 Shell，新来的 Shell 就不可能再拿到 2 了。现在最后一回 `ps` 看见的依然是 2，开头写下的文件也还在，咱们才有理由说这次一直是原来的 Shell 在跟咱们打交道。

您要是想靠文件还在就证明 Shell 没换过，那也差了一步。`probe` 存在 `Kernel` 自己的 `RamFs` 里，真正去写它的是很早就退出了的 `write`，读它的又是刚创建出来的 `cat`。就算咱们在同一次开机里换过 Shell，内核的目录照样可以留下来。刚才整个 `fault` 的地址空间都收回了，咱们也不希望它退出时把别的程序留下来的文件给删了。

## 哪一行是内核打的，哪一行得等父进程回来

请您再把 `user/system/shell.cpp` 打开一次。咱们没有在里面专门给 141 或 143 写处理代码。原来的 `run_child` 拿到 `Spawn` 返回的编号以后，走到的就是下面几行，您对着刚才的输出看就行了。

```cpp
const long kStatus = Wait(kPid);
if (kStatus < 0) {
    Print("wait failed\n");
} else if (kStatus > 0) {
    Print("exit ");
    print_status(kStatus);
    Print("\n");
}
```

当您读到 `fault: pid 7 cause 15 address 65536`，当前正在做事的还是内核。您看上回的代码，这行消息在 `tasks_.finish` 以前就已经送到串口去了。可下一行的 `exit 143` 得等 Shell 从 `Wait(7)` 拿到了正数，才轮到刚才的 `print_status` 把它打印出来。要是只出现了第一行，咱们就得查 `finish` 以后有没有人来运行 Shell，不能因为内核已经把数字打出来就断定等待成功了。

您再看 `run_child` 的返回类型，写的是 `void`。它不会把孩子的 143 当成自己的返回值一路交给 `init`。`Shell::execute` 只在遇到内建的 `exit` 时返回 `false`，咱们刚才运行的却是个外部命令。等 `run_child` 回来了，`execute` 返回的还是 `true`。您再回到 `Shell::run` 的这几行看看：

```cpp
case Edit::kReady:
    Print("\n");
    if (!execute()) {
        return 0;
    }
    Print("cppos> ");
    break;
```

这就解释了为什么您会在 `exit 143` 底下看到一个新的 `cppos>`。要是咱们把非零的孩子结果原样从 `Shell::run` 返回，`boot/user.cpp` 的 `Exit(Main(args))` 就会让 Shell 自己也跟着退掉，外面等它的 `init` 才有机会打印 `init: restarting shell`。这里的两个 `exit` 也别混了，一个是程序报给您看的退出结果，另一个才是您敲给 Shell 的命令。

## 把三次访问放进上回的串口测试

手工试完了，咱们给第十二站留下来的 `test/boot.cmake` 加几句。请您在 Ubuntu 敲下面的命令看看两个脚本怎么读串口记录。只要两边读到的都是 `file(STRINGS` 就行，行号跟笔者的不一样没关系。

```bash
cd ~/cppos-lab/mine
grep -n 'file(STRINGS' test/console.cmake test/boot.cmake
nano test/boot.cmake
```

> 要是上面的 `grep` 少找了一行，请您打开对应的脚本看看。旧版用的是 `file(READ ...)`，咱们可以对照 `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch12-shell/test/` 里的同名脚本来改。您眼前打开的是 `test/boot.cmake`，咱们在 `execute_process` 完成以后用这一行读结果：
>
> ```cmake
> file(STRINGS "${LOG}" output LIMIT_INPUT ${limit} NEWLINE_CONSUME NO_HEX_CONVERSION)
> ```
>
> 您再看 `test/console.cmake`，咱们等提示符的时候要在循环里反复读。等您核对好了，咱们还得回到 `test/boot.cmake` 接着写。
>
> ```cmake
> file(STRINGS "${LOG}" transcript LIMIT_INPUT ${LIMIT} NEWLINE_CONSUME NO_HEX_CONVERSION)
> ```

咱们要找的是串口里一行行的文字，有些固件打出来的横幅却可能夹着零字节。两边都用取文本的办法，就不至于因为横幅中间的零看不到后面的提示符。您看 `NEWLINE_CONSUME`，它把换行也保留在内容里了，后面才能拿命令和它紧跟的换行一起比。要是您给的是 Intel Hex 或 Motorola S-record 格式的文件，CMake 还会替咱们把它转成二进制。咱们用 `NO_HEX_CONVERSION` 把这个功能关掉了。<RefLink :id="1" preview="CMake 对 file(STRINGS) 和读取选项的说明。" />

请您找到 `step("write hello no" "write: save failed")`，在它和紧接着的 `step(hello "hello from user")` 之间插入下面三行。前面跑过的那次 `hello` 咱们也留着，正好可以比较故障前后打的字。

```cmake
step(fault "fault: pid " "cause 13 address 0" "exit 141")
step("fault kernel" "fault: pid " "cause 13 address 2149580800" "exit 141")
step("fault text" "fault: pid " "cause 15 address 65536" "exit 143")
```

您留意一下，咱们没有在 `"fault: pid "` 里面接着写 5、6、7。脚本在前面还运行了 `mem` 和 `test`，其中 `test` 又启动了两个孩子，和刚才手工敲的次序已经不一样了。咱们要求的是原因和地址对应得上，后面能找到对应的退出结果，还得能读到 `hello` 打出来的招呼。至于这里的编号，您可以从日志里找。

```bash
cmake --build build-13 --target check
grep -a -m1 -A10 '^cppos> fault' build-13/kernel.elf.serial.log
```

如果您的终端上只见测试通过却没有截出日志，咱们就用 `less build-13/kernel.elf.serial.log` 搜 `/fault: pid`。笔者在自动测试里的记录是：

```text
cppos> fault
fault: pid 12 cause 13 address 0
exit 141
cppos> fault kernel
fault: pid 13 cause 13 address 2149580800
exit 141
cppos> fault text
fault: pid 14 cause 15 address 65536
exit 143
cppos> hello
hello from user
```

::: warning
要是您看到了 `Unexpected number of 'fault: pid '`，别急着放宽脚本的检查。咱们每敲一次 `fault` 只应当结束一个孩子，日志里要是多出了一次故障，很可能是别的程序也没能正常运行。请把多出来的消息连同前面的命令一起找出来。要是敲完命令连提示符都不见了，您还得看脚本等的是哪一行，再回 `Shell::run` 和等待的代码查。
:::

咱们现在能让外部命令出错以后继续干活了。不过要是每出一次错，进程表里就偷偷少了一个能用的位置，您只跑一个 `hello` 恐怕还看不出来。下一篇咱们[把 check 补完整](./06-check.md)，让它一口气把剩下的位置全用上，再看看还回来的位置能不能接着用。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Kitware" title="CMake file: STRINGS" url="https://cmake.org/cmake/help/latest/command/file.html#strings" />
</ReferenceCard>

---
title: "第一次启动 C++ 内核"
description: "在 Linux 里编译 cppos，用 QEMU 启动一台 RISC-V 虚拟机，再把关机改成函数返回，看看串口输出和命令行各有什么变化。"
chapter: 1
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第一次启动 C++ 内核

[上一篇](./00-what-is-os.md)咱们说过，`main` 把 0 返回给的是操作系统，它替咱们读命令、找程序、管内存。今天咱们就去看一眼这个接住 0 的东西长什么样。

您看一下今天要跑的这段 C++23 代码。笔者从参考工程的 `boot/kernel.cpp` 里摘了这么几行，您不用跟着敲。

```cpp
extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

即便您头一回见到 `extern "C"`，也不耽误咱们读函数体（这玩意不复杂，就是告诉编译器哥导出的符号就叫`KernelMain`，收收你的三脚猫修饰功夫！）。

咱们用 `Print` 打印了一行字，接下来居然要调用 `Shutdown` 去请求关机了。打印完了，咱们从函数里退出来不就行了，怎么还要专门写个函数去关机呢？

咱们就在 Linux 终端里，拿这个现成的工程试一试。等工程跑起来了，您亲手把 `Shutdown();` 换成 `return;`，咱们重新编译再跑。笔者建议您两次都看到那行字以后，再多看一眼光标停在了哪里。

## 咱们要关的是哪台电脑

您打开终端，已经有一个 Linux 系统在工作了。您在终端里敲完一行命令按了回车，谁来读您敲的字、找出相应的程序来运行呢？干这个活儿的程序叫命令解释器，咱们用的叫 Bash。等程序结束了，您就会看到 Bash 的提示符。它的末尾通常有个 `$`，提醒您又可以输入命令了。

平时咱们在 Linux 下写的普通 C++ 程序，运行起来也有一段配套的代码负责调用 `main`。按 C++23 的规定，咱们在这样的 `main` 里写 `return 0;`，效果相当于正常退出函数后又调用了 `std::exit(0)` 来结束程序。等程序结束了，您就能在 Bash 里查到它的退出状态。咱们写的那个 0 表示成功。<RefLink :id="1" preview="普通 C++ 程序从 main 返回时会发生什么" />

那要是咱们自己来写操作系统呢？总不能为了试试写的代码能不能跑，就把手头正在用的 Linux 换掉吧。咱们在 Linux 里运行一个叫 QEMU 的程序，用它模拟出一台有处理器和内存的电脑。您甚至还能给它接上各种外设。咱们管这样模拟出来的电脑叫虚拟机。

咱们给虚拟机选的处理器用的是 RISC-V 指令集。您要知道处理器能执行哪些指令，这些指令又该怎么表示，就得去看它的指令集。后面您会看到 `riscv64`，这里的 64 表示咱们选的是 64 位的 RISC-V 处理器。您手头的电脑用别的处理器也没关系，执行这些指令的活儿交给 QEMU。

操作系统里负责管理处理器、内存等资源的那部分程序，咱们叫它内核。咱们给虚拟机装个什么内核呢？就用上面那段代码所在的 cppos。眼下咱们写的内核还小得很，连运行一个普通的 C++ 应用程序都做不到，能把字打印出来就挺不错了。

所以，您在 Linux 里运行的是 QEMU，在 QEMU 模拟的电脑里跑的才是 cppos。`Shutdown()` 要关的也就是虚拟机了。等 QEMU 退出了，您还在刚才的终端里。

## 动手之前

好了！到我们要点名几个工具的时间了！准备好你的终端了没朋友们！

```bash
clang++ --version
ld.lld --version # https://lld.llvm.org/，哈哈哈
llvm-objdump --version
cmake --version
ninja --version # 额，你喜欢Makefile也行，我无所谓，这个是cmake --build build -j的时候，会跑去调用ninja的
qemu-system-riscv64 --version
```

如果您看到 `command not found`，Bash 没找到您要运行的程序。请核对一下命令的拼写（特别是 `clang++` 末尾的两个加号），再回到首页的工具清单看看少了哪一个。

## 把参考工程单独留一份

咱们给这个项目找个固定的位置。`~` 代表您当前用户的家目录，咱们用 `/` 把一层层目录名隔开。下面用 `mkdir` 在家目录里新建一个叫 `cppos-lab` 的目录，用 `cd` 切换到刚建好的目录，再用 `pwd` 看看咱们现在站在哪个目录下。

```bash
mkdir ~/cppos-lab
cd ~/cppos-lab
pwd
```

您看到的路径末尾应当是 `/cppos-lab`。如果 `mkdir` 报了 `File exists`，说明同名目录已经有了。您可以在进入目录以后敲 `ls`，看看里面原来放了些什么。咱们一会儿用 `source` 存下载的代码，另建一个 `reference` 放要动手改的副本。如果您已经做过这个实验，就别往已有的目录里重复复制了。

如果您已经有教程的完整仓库，直接跳过下面下载代码的几行命令就行了。整个教程仓库里还有别的卷，咱们只想取这一章的代码，犯不着把整套教程连同过去的修改记录都下载下来。

```bash
cd ~/cppos-lab
git clone --depth 1 --filter=blob:none --sparse https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP.git source
cd ~/cppos-lab/source
git sparse-checkout set code/volumn_codes/vol8-labs/cppos/ch01-boot
```

咱们用 `git clone` 取回的仓库放在 `source` 里面。`--depth 1` 让 Git 只取最近的一层提交历史，`--filter=blob:none` 则让 Git 按需下载文件的内容。因为咱们加了 `--sparse`，刚取回来时只看得到仓库顶层的文件。到了最后一行，咱们才告诉 Git 要把哪个目录里的代码取出来。

如果您用的是已有的完整仓库，请您进入仓库根目录，也就是用 `ls` 能同时看到 `code` 和 `documents` 的那一层。如果您刚按上面的命令下载完代码，现在就已经在仓库根目录下了。咱们用 `cp` 复制工程，加上 `-r` 表示连同子目录里的内容一起复制。

```bash
cp -r code/volumn_codes/vol8-labs/cppos/ch01-boot ~/cppos-lab/reference
cd ~/cppos-lab/reference
ls CMakeLists.txt boot/kernel.cpp
```

您看到 `ls` 列出了两个文件，咱们就可以在 `reference` 里动手了。待会儿即便把代码改乱了，仓库里的原件还在。要是您看到了 `No such file or directory`，咱们就得检查一下 `git sparse-checkout set` 的输出有没有报错。还有个可能是您复制之前 `reference` 就已经存在了，您敲个 `ls` 看看里面有没有多套一层 `ch01-boot`。

## 编译好了，怎么运行呢

咱们在 `reference` 里面执行下面几行。如果您刚好关掉了终端，啊，别这样，常打开一个终端。重新打开以后从 `cd` 接着做。

```bash
cd ~/cppos-lab/reference
cmake -S . -B build -G Ninja
cmake --build build
ls build/kernel.elf
```

> 不太熟悉cmake的话，额，去看看第七章的engineering吧=-=

这两行各干什么，笔者还是简单交代一下。工程根目录下有个叫 `CMakeLists.txt` 的文件，里面写着这个工程有哪些源文件、要开哪些编译选项。第一行的 `cmake` 是配置，`-S .` 说源码就在当前目录，`-B build` 说生成的构建文件都放到 `build` 里，`-G Ninja` 是挑 Ninja 来当真正执行编译的工具。配置完了，`build` 里就有了一份 Ninja 读得懂的清单，第二行的 `cmake --build build` 才是真的去编译和链接。今天记住这两行的分工就够了，CMake 为什么要分成配置和构建两步，第七章会讲。

等编译和链接都完成了，您会看到 `ls` 列出 `build/kernel.elf`。嘿嘿，这个就是我们QEMU要的内核了。咱们把内核保存成了 ELF 格式的文件，除了处理器能执行的指令，里面还记着这些内容要放到内存的什么位置、程序从哪个地址开始执行。

平时咱们编译了一个 Linux 程序，在文件名前面加上 `./` 往往就能运行了。这回您可别敲 `./build/kernel.elf`。咱们编出来的是给虚拟机启动用的 RISC-V 内核，没法当普通的 Linux 程序运行。参考工程给咱们写好了一个叫 `run` 的构建目标，您执行它就能让 QEMU 带着刚编好的内核启动了。

```bash
cmake --build build --target run
```

您不用等着弹出另一个窗口。咱们模拟的电脑上有个串口，程序可以通过它一个字符一个字符地往外发数据。工程让 QEMU 把串口接到了现在这个终端上，所以您会看到一大段文字滚了过去（上面的不少内容，是OpenSBI输出的，不管，不是我们的）。请您在里面找一找下面的输出（只看就行了）。

```text
cppos: supervisor online
```

这回您应该紧接着就能看到 Bash 的提示符。咱们开头看过的 `Print` 打印的正是这一行，末尾的 `\n` 让光标换到了下一行。可问题也跟着来了，函数里明明只打印了一行，前面那一大段又是谁写的？

## 往上翻翻串口输出

您把终端往上滚，找到用大号字符拼出来的 OpenSBI 字样。笔者这次在它上面看到了这么一行，您装到的版本号可能不同。

```text
OpenSBI v1.8.1
```

咱们给 QEMU 选的虚拟机型号叫 `virt`。用这个型号的默认配置启动，QEMU 会装入一段叫 OpenSBI 的固件。咱们在这里说的固件，就是开机时替内核准备运行环境的一段程序。咱们写的内核还没开始执行，OpenSBI 就已经在虚拟机里运行了，连它认出来的设备都打印到串口上了。<RefLink :id="2" preview="QEMU 的 RISC-V virt 机型如何加载默认固件与内核" />

咱们顺着 `Platform` 开头的几行往下看，找找负责显示文字的控制台。笔者这边对应的是这一行。

```text
Platform Console Device     : uart8250
```

`uart8250` 就是这里用的串口设备。咱们看到 OpenSBI 的输出，已经知道从虚拟机的串口到终端这段路能走通。可您哪怕看到了满屏的设备信息，也还没看到自个儿写的 C++ 代码跑起来。请您再往下找找 `Next Address`，笔者把挨在一起的几行摘了出来。

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Arg1           : 0x0000000087e00000
Domain0 Next Mode           : S-mode
```

咱们读第一行和第三行。`Next Address` 说的是 OpenSBI 准备交给处理器继续执行的地址，去掉前面的零就是 `0x80200000`，`0x` 表示后面写的是十六进制数。等咱们自己安排内核在内存里的位置时，还会再碰到这个地址。那 `Next Mode` 里的 `S-mode` 是什么意思呢？

您平时写个应用程序，能让它随便改掉操作系统正在用的内存吗？要是可以，那咱们写错个指针，别的程序也跟着遭殃。RISC-V 处理器有不同的特权级，用来限制当前执行的代码能做哪些事。

咱们写的普通应用程序一般在用户态（U 模式）下运行。操作系统内核要管理别的程序，咱们让它运行在权限更高的 Supervisor 态（S 模式）。还有个权限更高的机器态（M 模式），这回运行在机器态的就是 OpenSBI。<RefLink :id="3" preview="RISC-V 的特权级和 Supervisor 态程序使用的 SBI 接口" />

现在您再看 `Next Mode`，OpenSBI 准备让接下来的内核在 Supervisor 态运行。刚才那句 `supervisor online` 里的 `supervisor` 就是这么来的。不过您要是把字符串改成别的，处理器的特权级可不会跟着变。咱们看到了打印出来的字，可以确定的是内核已经执行到了 `Print`。

那 OpenSBI 把处理器交给咱们以后，还有用吗？有。SBI 指的是 Supervisor 态二进制接口，规定了 Supervisor 态的程序怎样向底下的运行环境请求服务。咱们这个内核还不会自己摆弄串口，`Print` 用的就是 SBI 提供的服务，请 OpenSBI 把咱们的字符发出去。连您在开头看到的 `Shutdown`，用的也是同一套接口。

## 把关机改成返回

既然咱们想知道少了关机请求会怎么样，那就只改 `Print` 下面的 `Shutdown();`。动手前咱们把原文件备份成 `boot/kernel.cpp.bak`，等做完了好用它恢复。

```bash
cd ~/cppos-lab/reference
cp -i boot/kernel.cpp boot/kernel.cpp.bak
```

这里的 `-i` 让 `cp` 覆盖已有文件前问您一声。如果您上次做到一半停了下来，备份已经有了，请回答 `n` 保留原来的备份。用您喜欢的编辑器打开 `boot/kernel.cpp`，您应该能认出开头那段代码。这是咱们头一回改文件，往后每一篇咱们只说打开哪个文件，保存和退出按您编辑器的习惯来。要是打开的是一张空白页，先别往里写东西，关掉它，回去核对一下刚才敲的目录和文件名。

您用方向键把光标移到 `Shutdown();` 那一行的末尾，用退格键删掉函数调用的整句代码，换成 `return;` 就行了。因为 `KernelMain` 的返回类型是 `void`，咱们在这里不写 `return 0;`。下面只列出改好的函数供您核对，文件开头的 `#include` 留着，可别把整个文件都替换了。

```cpp
extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    return;
}
```

改好保存，回到命令行。编辑器只改了源文件，要让虚拟机跑到刚写的 `return;`，咱们还得重新编译。注意，这一次的话，如果您不做任何操作，qemu会看起来停在咱们的终端中哦，需要您Ctrl + C退出去~

```bash
cmake --build build --target run
```

如果你不想按Ctrl + C退出去，让 `timeout` 给 QEMU 限时五秒。要是您看见光标停在打印出来的字下面，等满五秒就好了，您用不着重启电脑。

```bash
echo $?
```

`echo` 把后面的内容显示出来。咱们用的 `$?` 是 Bash 记下的上一条命令的退出状态。这里咱们查的是 `timeout` 的退出状态，跟虚拟机里的 `KernelMain` 没有直接关系。按刚才的用法，124 表示咱们等满了五秒也没等到 QEMU 自己退出，因而 `timeout` 终止了它。<RefLink :id="4" preview="GNU timeout 的时间限制和退出状态" /> 您要是又敲了一遍 `echo $?`，这回读到的可就是上一次 `echo` 的退出状态了。

所以咱们得把屏幕上的字和退出状态放在一起看。您光看一个 124，没法知道这五秒花在了哪里。连 `cppos: supervisor online` 都没出现的话，咱们还不能说内核已经跑到了打印这一步。可要是只给您看 `cppos: supervisor online`，您又能分得出刚才跑的是哪一版内核吗？

## 把关机请求放回去

等提示符回来了，咱们把备份复制回去。这次 `cp` 会用保存下来的原文覆盖 `boot/kernel.cpp`，如果您另外还改了什么想保留的内容，记得给改过的文件另存一份。接下来咱们照旧编译，用工程的 `run` 目标再启动一次。

```bash
cd ~/cppos-lab/reference
cp boot/kernel.cpp.bak boot/kernel.cpp
cmake --build build
cmake --build build --target run
```

您应该又能在那行字后面很快看到提示符了。要是您怀疑多等的那几秒和换了启动命令有关，不妨在这个目录里把上面的 `timeout 5s` 那一整行再跑一遍，紧跟着用 `echo $?` 查一下它的退出状态。这回 QEMU 自己就退出了，咱们用不着等满五秒，正常结束时拿到的是 0。

开头的疑问倒是还剩了一半。平时咱们从 `main` 返回，有调用它的代码接着替咱们结束程序。那虚拟机里调用 `KernelMain` 的又是谁？函数已经返回了，处理器接着执行什么，为什么 QEMU 还不退出？等咱们写到[内核怎样请求关机](./05-shutdown.md)，再回头看看刚才的五秒钟里处理器在干什么。

您把已经跑通的 `reference` 留着。下一篇咱们[从空目录开始给 RISC-V 编译 C++ 代码](./02-cross-compile.md)，亲手做出刚才交给 CMake 和 Ninja 去做的第一步。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Main function" url="https://en.cppreference.com/cpp/language/main_function" />
<ReferenceItem :id="2" author="QEMU" title="RISC-V System emulator" url="https://www.qemu.org/docs/master/system/target-riscv.html" />
<ReferenceItem :id="3" author="RISC-V International" title="The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, Introduction" url="https://docs.riscv.org/reference/isa/v20250508/priv/priv-intro.html" />
<ReferenceItem :id="4" author="GNU" title="timeout: Run a command with a time limit" url="https://www.gnu.org/software/coreutils/manual/html_node/timeout-invocation.html" />
</ReferenceCard>

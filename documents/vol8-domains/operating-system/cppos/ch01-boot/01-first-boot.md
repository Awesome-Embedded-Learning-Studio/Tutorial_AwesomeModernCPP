---
title: "第一次启动 C++ 内核"
description: "在 WSL2 的 Ubuntu 24.04 里编译 cppos，用 QEMU 启动一台 RISC-V 虚拟机，再把关机改成函数返回，看看串口输出和命令行各有什么变化。"
chapter: 1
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

# 第一次启动 C++ 内核

咱们写第一个 C++ 程序的时候，在 `main` 里打印了一行字，末尾写了个 `return 0;`。程序跑完了，终端里又能敲命令了。这个现象太平常了，以至于咱们可能从来没想过，`main` 把这个 0 返回给谁了呢？

您看一下今天要跑的这段 C++23 代码。笔者从参考工程的 `boot/kernel.cpp` 里摘了这么几行，您不用跟着敲。

```cpp
extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

即便您头一回见到 `extern "C"`，也不耽误咱们读函数体。咱们用 `Print` 打印了一行字，接下来居然要调用 `Shutdown` 去请求关机了。打印完了，咱们从函数里退出来不就行了，怎么还要专门写个函数去关机呢？

咱们就在 Windows 上打开 WSL2 的 Ubuntu 24.04 终端，拿这个现成的工程试一试。等工程跑起来了，您亲手把 `Shutdown();` 换成 `return;`，咱们重新编译再跑。笔者建议您两次都看到那行字以后，再多看一眼光标停在了哪里。

## 咱们要关的是哪台电脑

您打开 Ubuntu，已经有一个 Linux 系统在工作了。您在终端里敲完一行命令按了回车，谁来读您敲的字、找出相应的程序来运行呢？干这个活儿的程序叫命令解释器。Ubuntu 默认用的是 Bash。等程序结束了，您就会看到 Bash 的提示符。它的末尾通常有个 `$`，提醒您又可以输入命令了。

平时咱们在 Linux 下写的普通 C++ 程序，运行起来也有一段配套的代码负责调用 `main`。按 C++23 的规定，咱们在这样的 `main` 里写 `return 0;`，效果相当于正常退出函数后又调用了 `std::exit(0)` 来结束程序。等程序结束了，您就能在 Bash 里查到它的退出状态。咱们写的那个 0 表示成功。<RefLink :id="1" preview="普通 C++ 程序从 main 返回时会发生什么" />

那要是咱们自己来写操作系统呢？总不能为了试试写的代码能不能跑，就把手头正在用的 Linux 换掉吧。咱们在 Linux 里运行一个叫 QEMU 的程序，用它模拟出一台有处理器和内存的电脑。您甚至还能给它接上各种外设。咱们管这样模拟出来的电脑叫虚拟机。

咱们给虚拟机选的处理器用的是 RISC-V 指令集。您要知道处理器能执行哪些指令，这些指令又该怎么表示，就得去看它的指令集。后面您会看到 `riscv64`，这里的 64 表示咱们选的是 64 位的 RISC-V 处理器。您手头的电脑用别的处理器也没关系，执行这些指令的活儿交给 QEMU。

操作系统里负责管理处理器、内存等资源的那部分程序，咱们叫它内核。咱们给虚拟机装个什么内核呢？就用上面那段代码所在的 cppos。眼下咱们写的内核还小得很，连运行一个普通的 C++ 应用程序都做不到，能把字打印出来就挺不错了。

所以，您在 Ubuntu 里运行的是 QEMU，在 QEMU 模拟的电脑里跑的才是 cppos。`Shutdown()` 要关的也就是虚拟机了。等 QEMU 退出了，您还在刚才的 Ubuntu 终端里，连 Windows 的窗口都不用关。

## 在 Ubuntu 里把工具装好

下面的命令都请您在 Ubuntu 终端里敲，别敲进 Windows 的 PowerShell。Ubuntu 把软件做成了一个个包，咱们用 `apt` 下载安装。`update` 用来更新本地的软件包清单，等它执行完了，咱们再用 `install` 安装清单里的软件。

```bash
sudo apt update
sudo apt install build-essential clang-20 lld-20 llvm-20 libclang-rt-20-dev \
    cmake ninja-build qemu-system-misc qemu-system-data gdb-multiarch git nano
```

因为装软件要用到管理员的权限，所以咱们在两条命令前面都加了 `sudo`。要安装的软件有点多，笔者在中间用反斜杠 `\` 换了行。请您把它留在行尾，后面别再敲多余的空格。

如果终端问您要密码，就输入创建 Ubuntu 用户时设的密码再按回车。输入的时候屏幕上连星号都没有，您照常输就行。等 `apt` 列出了要安装的包，问您是否继续时，您输入 `y` 再回车。后面编译、运行内核都用不着 `sudo` 了。

这么长一串，咱们现在只认几个马上要用的。取代码用的是 Git，编辑文件用的是 nano。咱们让 Clang 编译 C++，编译出来的几份代码要用 LLD 链接成一个文件。至于哪些文件要编译、选什么参数，咱们让 CMake 读工程里的配置，生成的构建规则就交给 Ninja 去执行了。调试用的 `gdb-multiarch` 也顺手装上，往后咱们要用它看处理器执行到了哪一行。

有个名字您恐怕不大好猜。咱们在 Ubuntu 24.04 上装的是 `qemu-system-misc`，用的时候敲的却是 `qemu-system-riscv64`，因为这个包里放了好几种处理器的模拟器。<RefLink :id="2" preview="Ubuntu 24.04 将 riscv64 模拟器放在 qemu-system-misc 中" /> 如果您用的是 Ubuntu 26.04，把安装命令中的 `qemu-system-misc` 换成 `qemu-system-riscv` 即可。<RefLink :id="3" preview="Ubuntu 26.04 的 RISC-V 模拟器单独打包" />

您可能已经装过 Clang 了，为什么笔者还特地在包名后面写了个 20？因为第一站的内核用到的头文件很少，能把它编译出来的工具，到了后面不一定还够用。笔者试了 Ubuntu 24.04 的 Clang 18.1.3，等咱们在[第三站给内核装上虚拟内存](../ch03-sv39/index.md)时，工程就编不过去了。咱们从开头就用 Ubuntu 更新仓库里的 `clang-20` 和 `lld-20`，您就不用写到中途再换编译器了。<RefLink :id="7" preview="Ubuntu 24.04 更新仓库里的 Clang 20" /><RefLink :id="8" preview="Ubuntu 24.04 更新仓库里的 LLD 20" />

咱们还装了 `llvm-20`，后面查看机器指令用的 `llvm-objdump` 就在里面。等咱们到了第二站，编译器给 Linux 程序加的内存检查还要用到配套的运行库，所以笔者把 `libclang-rt-20-dev` 也写进了安装命令。<RefLink :id="9" preview="LLVM 20 的工具和安装位置" /><RefLink :id="10" preview="Clang 20 配套的运行库开发包" />

如果您看到 `Unable to locate package clang-20`，咱们用 `apt-cache policy clang-20` 看看有没有可安装的版本。您找不到候选版本的话，可以在 `软件和更新` 里检查是否启用了社区维护的软件和推荐更新。可咱们用的是 WSL，手头只有个终端怎么办？

咱们用 `lsb_release -ds` 确认装的是 Ubuntu 24.04，接着请您用 `cat /etc/apt/sources.list.d/ubuntu.sources` 看看软件源。咱们只改 Ubuntu 24.04 自带的 deb822 格式的源，您会看到好几行合起来写一个源，两个源之间还空了一行。要是您找不到这个文件，或者您用的是单位配好的源、老式的单行写法，就别跟着改了。您可以对照 Ubuntu 的手册查自己的配置。<RefLink :id="11" preview="Ubuntu 24.04 的软件源格式和各字段的写法" />

请您找到 `Suites:` 里有 `noble` 的那一段。咱们要装的 `clang-20` 就在 `noble-updates` 的 `universe` 组件里。您看看 `Suites:` 这一行里有没有 `noble-updates`？同一段里的 `Components:` 呢？咱们在这里得能找到 `universe`。要是两处都有了，咱们就不用改文件了，您回头看看 `sudo apt update` 有没有报错。

真少了一项，咱们动手前把原件备份到 `/root`。如果 `cp` 问您要不要覆盖旧备份，请您回答 `n`，换个没用过的备份名再试。

```bash
sudo cp -i /etc/apt/sources.list.d/ubuntu.sources /root/ubuntu.sources.cppos-backup
```

等备份成功了，您再用 `sudoedit /etc/apt/sources.list.d/ubuntu.sources` 打开原文件。您只在缺项的那行末尾加个空格，再补上缺的那个名字。原来的地址 `URIs:` 和指定签名密钥的 `Signed-By:` 咱们都别动，写着 `noble-security` 的安全更新那一段也原样留着。如果您打开的是 nano，按 `Ctrl+O` 再按回车就保存了，接着您按 `Ctrl+X` 退出。

咱们重新执行 `sudo apt update`，这回您再用 `apt-cache policy clang-20` 看看。您看到候选版本号了，就可以重新执行上面的安装命令了。

要是您改错了，而且您备份后没做过其他改动，咱们就用 `sudo cp /root/ubuntu.sources.cppos-backup /etc/apt/sources.list.d/ubuntu.sources` 恢复原件。您换过备份名的话，恢复时也得用您起的名字。恢复完了咱们再跑一次 `sudo apt update`。

## 怎么让咱们的终端用上刚装好的版本

请您在安装完软件的终端里再敲下面两行。咱们以后用的命令叫 `clang++`，末尾并没有装软件时写的版本号。Bash 会按 `PATH` 里列出的目录顺序找程序，所以咱们把刚装好的工具目录放在最前面，冒号后面的 `$PATH` 则保留了原来的搜索路径。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
command -v clang clang++ ld.lld llvm-objdump llvm-readelf llvm-nm
```

请您看看列出来的路径是不是都以 `/usr/lib/llvm-20/bin/` 开头。要是您在另一个窗口敲 `clang++` 看到的还是旧版本，那是因为咱们刚才的 `export` 只管当前这个 Bash 和它启动的程序。**您每次新开 Ubuntu 终端，都得再敲一次上面的 `export`**。您想换回原来的工具，关掉窗口再打开就行了，咱们没有动系统的默认设置。

要是您原来就有配套的工具，而且已经能编过后面几站的工程，咱们就沿用您验证过的版本。您可以跳过指定 LLVM 20 目录的 `export`，也不用为了跟笔者的版本号一样重新安装。

咱们让几个工具各自报一下版本，顺带熟悉一下刚才提到的提示符。您每敲完一行，等版本信息出来了，提示符也回来了，咱们就可以敲下一行了。

```bash
clang++ --version
ld.lld --version
llvm-objdump --version
cmake --version
ninja --version
qemu-system-riscv64 --version
```

您按上面的命令装了 LLVM 20，开头三个工具报的主版本号都应该是 20。笔者拿 Ubuntu 软件包里的编译器和链接器试过，摘出来的版本信息如下：

```text
Ubuntu clang version 20.1.2 (0ubuntu1~24.04.3)
Ubuntu LLD 20.1.2 (compatible with GNU linkers)
```

如果您看到 `command not found`，Bash 没找到您要运行的程序。请核对一下命令的拼写（特别是 `clang++` 末尾的两个加号），再往上翻翻 `apt` 安装时的输出有没有报错。要是找不到的是 `qemu-system-riscv64`，您可以用 `lsb_release -ds` 查看 Ubuntu 的版本，对照上面的包名补装。

## 把参考工程单独留一份

咱们在 Ubuntu 里给这个项目找个固定的位置。`~` 代表您当前用户的家目录，咱们用 `/` 把一层层目录名隔开。下面用 `mkdir` 在家目录里新建一个叫 `cppos-lab` 的目录，用 `cd` 切换到刚建好的目录，再用 `pwd` 看看咱们现在站在哪个目录下。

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

如果您用的是已有的完整仓库，请您在 Ubuntu 里进入仓库根目录，也就是用 `ls` 能同时看到 `code` 和 `documents` 的那一层。如果您刚按上面的命令下载完代码，现在就已经在仓库根目录下了。咱们用 `cp` 复制工程，加上 `-r` 表示连同子目录里的内容一起复制。

```bash
cp -r code/volumn_codes/vol8-labs/cppos/ch01-boot ~/cppos-lab/reference
cd ~/cppos-lab/reference
ls CMakeLists.txt boot/kernel.cpp
```

您看到 `ls` 列出了两个文件，咱们就可以在 `reference` 里动手了。待会儿即便把代码改乱了，仓库里的原件还在。要是您看到了 `No such file or directory`，咱们就得检查一下 `git sparse-checkout set` 的输出有没有报错。还有个可能是您复制之前 `reference` 就已经存在了，您敲个 `ls` 看看里面有没有多套一层 `ch01-boot`。

## 编译好了，怎么运行呢

咱们在 `reference` 里面执行下面几行。如果您刚好关掉了终端，重新打开以后请您记得用上面的 `export` 选好工具，咱们再从 `cd` 接着做。

如果您以前在 `build` 里用过别的编译器，CMake 可能还记着旧工具的路径。请您把下面 `-B` 后面的目录名换成没用过的 `build-llvm20`。后面咱们也跟着用 `cmake --build build-llvm20` 和 `build-llvm20/kernel.elf`，您原来的目录和写好的代码都不用动。

```bash
cd ~/cppos-lab/reference
cmake -S . -B build -G Ninja
cmake --build build
ls build/kernel.elf
```

您看，`-S` 后面只跟了一个点。咱们用这个点表示当前目录，告诉 CMake 该到哪里去读工程的 `CMakeLists.txt`。`-B build` 让它另建一个 `build` 目录存放构建时产生的文件，`-G Ninja` 指定咱们用 Ninja。到了下一行，怎么连着写了两次 `build` 呢？带两个短横线的 `--build` 是让 CMake 开始构建，后面的 `build` 才是刚才取的目录名。

等编译和链接都完成了，您会看到 `ls` 列出 `build/kernel.elf`。咱们把内核保存成了 ELF 格式的文件，除了处理器能执行的指令，里面还记着这些内容要放到内存的什么位置、程序从哪个地址开始执行。

假如您在编译时看到了 `error:`，请回头查最早报错的地方。尤其是重新编译的时候，目录里可能还有上一次留下的文件，咱们光看文件在不在可不行。

平时咱们编译了一个 Linux 程序，在文件名前面加上 `./` 往往就能运行了。这回您可别敲 `./build/kernel.elf`。咱们编出来的是给虚拟机启动用的 RISC-V 内核，没法当普通的 Linux 程序运行。参考工程给咱们写好了一个叫 `run` 的构建目标，您执行它就能让 QEMU 带着刚编好的内核启动了。

```bash
cmake --build build --target run
```

您不用等着弹出另一个窗口。咱们模拟的电脑上有个串口，程序可以通过它一个字符一个字符地往外发数据。工程让 QEMU 把串口接到了现在这个终端上，所以您会看到一大段文字滚了过去。请您在里面找一找下面的输出（只看就行了）。

```text
cppos: supervisor online
```

这回您应该紧接着就能看到 Bash 的提示符。咱们开头看过的 `Print` 打印的正是这一行，末尾的 `\n` 让光标换到了下一行。可问题也跟着来了，函数里明明只打印了一行，前面那一大段又是谁写的？

## 往上翻翻串口输出

您把终端往上滚，找到用大号字符拼出来的 OpenSBI 字样。笔者这次在它上面看到了这么一行，您装到的版本号可能不同。

```text
OpenSBI v1.8.1
```

咱们给 QEMU 选的虚拟机型号叫 `virt`。用这个型号的默认配置启动，QEMU 会装入一段叫 OpenSBI 的固件。咱们在这里说的固件，就是开机时替内核准备运行环境的一段程序。咱们写的内核还没开始执行，OpenSBI 就已经在虚拟机里运行了，连它认出来的设备都打印到串口上了。<RefLink :id="4" preview="QEMU 的 RISC-V virt 机型如何加载默认固件与内核" />

> 您要是用默认固件就能开机，下面的命令不用改。如果您需要自己指定 OpenSBI 固件，咱们就在 `cmake -S . -B build -G Ninja` 末尾加上 `-DCPPOS_SBI="实际绝对路径"`，双引号里请您填好固件文件的绝对路径。咱们重新执行改好的配置命令，再跑一次 `run` 就用上它了。
>
> 换了个构建目录，怎么又找不到固件了？因为 CMake 只把刚才的设置记在了当前构建目录里，您每换一个构建目录都得在配置时再带上这个选项。咱们的工程不读同名的环境变量，您只在 Bash 里用 `export` 可不行。后面咱们还有直接运行 `qemu-system-riscv64` 的命令，那时候请您把 `-bios default` 里的 `default` 换成同一个带双引号的绝对路径。<RefLink :id="12" preview="CMake 在构建目录里保存配置选项" />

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

咱们写的普通应用程序一般在用户态（U 模式）下运行。操作系统内核要管理别的程序，咱们让它运行在权限更高的主管态（S 模式）。还有个权限更高的机器态（M 模式），这回运行在机器态的就是 OpenSBI。<RefLink :id="5" preview="RISC-V 的特权级和主管态程序使用的 SBI 接口" />

现在您再看 `Next Mode`，OpenSBI 准备让接下来的内核在主管态运行。刚才那句 `supervisor online` 里的 `supervisor` 就是这么来的。不过您要是把字符串改成别的，处理器的特权级可不会跟着变。咱们看到了打印出来的字，可以确定的是内核已经执行到了 `Print`。

那 OpenSBI 把处理器交给咱们以后，还有用吗？有。SBI 指的是主管态二进制接口，规定了主管态的程序怎样向底下的运行环境请求服务。咱们这个内核还不会自己摆弄串口，`Print` 用的就是 SBI 提供的服务，请 OpenSBI 把咱们的字符发出去。连您在开头看到的 `Shutdown`，用的也是同一套接口。

## 把关机改成返回

既然咱们想知道少了关机请求会怎么样，那就只改 `Print` 下面的 `Shutdown();`。动手前咱们把原文件备份成 `boot/kernel.cpp.bak`，等做完了好用它恢复。

```bash
cd ~/cppos-lab/reference
cp -i boot/kernel.cpp boot/kernel.cpp.bak
nano boot/kernel.cpp
```

这里的 `-i` 让 `cp` 覆盖已有文件前问您一声。如果您上次做到一半停了下来，备份已经有了，请回答 `n` 保留原来的备份。进了 nano，您应该能认出开头那段代码。要是打开的是一张空白页，您就按 `Ctrl+X` 直接退出，别往里写东西了，回去核对一下刚才敲的目录和文件名。

您用方向键把光标移到 `Shutdown();` 那一行的末尾，用退格键删掉函数调用的整句代码，换成 `return;` 就行了。因为 `KernelMain` 的返回类型是 `void`，咱们在这里不写 `return 0;`。下面只列出改好的函数供您核对，文件开头的 `#include` 留着，可别把整个文件都替换了。

```cpp
extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    return;
}
```

您看 nano 底下的 `^O`，那个尖角表示要按住键盘上的 `Ctrl`，后面跟的是字母 O。咱们按 `Ctrl+O` 保存，nano 会在底部问您要写入哪个文件，保留原来的文件名按回车就行了。这时候您再按 `Ctrl+X` 退出，咱们就回到了命令行。编辑器只改了源文件，要让虚拟机跑到刚写的 `return;`，咱们还得重新编译。

```bash
cmake --build build
```

::: warning 这一遍请让 Ubuntu 帮忙计时
您这次别直接用 `run`。咱们刚刚删掉了关机请求，有可能一直等不到 QEMU 退出了。下面让 Ubuntu 里的 `timeout` 给 QEMU 限时五秒。要是您看见光标停在打印出来的字下面，等满五秒就好了，您用不着重启电脑。要是误用了 `run`，您可以在这个终端按 `Ctrl+C` 中断运行，再用下面的命令重做。
:::

咱们把 `run` 用的 QEMU 命令写出来，在开头加了个 `timeout 5s`。`-machine virt` 选刚才的机型，咱们用 `-m 128M` 分给虚拟机 128 MiB 的内存，用 `-smp 1` 指定处理器的数目为 1。您还能在里面找到 `-bios default`，选的就是默认的 OpenSBI 固件。把串口接到当前终端的参数是 `-serial stdio`，末尾 `-kernel` 后面跟的就是咱们刚编好的文件。

下面长长的一行是一条命令，您可以整行复制。等提示符回来了，紧接着就敲下一框的 `echo $?`，中间别插别的命令。

```bash
timeout 5s qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default -display none -serial stdio -monitor none -nic none -no-reboot -kernel build/kernel.elf
```

```bash
echo $?
```

笔者这次看到的最后一行内核输出，跟刚才看到的完全一样。

```text
cppos: supervisor online
```

区别在这行字的后面。刚才光标换了行，咱们就能继续敲命令了。这次却空等了一会儿，到了五秒，`timeout` 才结束了 QEMU。有的版本还会显示一行 QEMU 收到终止信号的消息。您紧接着敲的 `echo $?` 显示了多少呢？笔者这次记录到的是下面这个数。

```text
124
```

`echo` 把后面的内容显示出来。咱们用的 `$?` 是 Bash 记下的上一条命令的退出状态。这里咱们查的是 `timeout` 的退出状态，跟虚拟机里的 `KernelMain` 没有直接关系。按刚才的用法，124 表示咱们等满了五秒也没等到 QEMU 自己退出，因而 `timeout` 终止了它。<RefLink :id="6" preview="GNU timeout 的时间限制和退出状态" /> 您要是又敲了一遍 `echo $?`，这回读到的可就是上一次 `echo` 的退出状态了。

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

开头的疑问倒是还剩了一半。平时咱们从 `main` 返回，有调用它的代码接着替咱们结束程序。那虚拟机里调用 `KernelMain` 的又是谁？函数已经返回了，处理器接着执行什么，为什么 QEMU 还不退出？等咱们写到[内核怎样请求关机](./08-shutdown.md)，再回头看看刚才的五秒钟里处理器在干什么。

您把已经跑通的 `reference` 留着。下一篇咱们[从空目录开始给 RISC-V 编译 C++ 代码](./02-cross-compile.md)，亲手做出刚才交给 CMake 和 Ninja 去做的第一步。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Main function" url="https://en.cppreference.com/cpp/language/main_function" />
<ReferenceItem :id="2" author="Ubuntu" title="qemu-system-misc binary package in Ubuntu Noble amd64" url="https://launchpad.net/ubuntu/noble/amd64/qemu-system-misc" />
<ReferenceItem :id="3" author="Ubuntu" title="qemu-system-riscv binary package in Ubuntu Resolute amd64" url="https://launchpad.net/ubuntu/resolute/amd64/qemu-system-riscv" />
<ReferenceItem :id="4" author="QEMU" title="RISC-V System emulator" url="https://www.qemu.org/docs/master/system/target-riscv.html" />
<ReferenceItem :id="5" author="RISC-V International" title="The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, Introduction" url="https://docs.riscv.org/reference/isa/v20250508/priv/priv-intro.html" />
<ReferenceItem :id="6" author="GNU" title="timeout: Run a command with a time limit" url="https://www.gnu.org/software/coreutils/manual/html_node/timeout-invocation.html" />
<ReferenceItem :id="7" author="Ubuntu" title="clang-20 in noble-updates" url="https://packages.ubuntu.com/noble-updates/clang-20" />
<ReferenceItem :id="8" author="Ubuntu" title="lld-20 in noble-updates: amd64 file list" url="https://packages.ubuntu.com/noble-updates/amd64/lld-20/filelist" />
<ReferenceItem :id="9" author="Ubuntu" title="llvm-20 in noble-updates: amd64 file list" url="https://packages.ubuntu.com/noble-updates/amd64/llvm-20/filelist" />
<ReferenceItem :id="10" author="Ubuntu" title="libclang-rt-20-dev in noble-updates" url="https://packages.ubuntu.com/noble-updates/libclang-rt-20-dev" />
<ReferenceItem :id="11" author="Ubuntu" title="sources.list(5) — List of configured APT data sources" url="https://manpages.ubuntu.com/manpages/noble/man5/sources.list.5.html" />
<ReferenceItem :id="12" author="Kitware" title="cmake(1): Generate a Project Buildsystem" url="https://cmake.org/cmake/help/latest/manual/cmake.1.html" />
</ReferenceCard>

---
title: "RV64 内核里，哪些 C++ 头文件还能用？"
description: "让 Clang 分别给 Linux 和 RV64 编译一段用到 array 和 memory 的 C++23 代码，给裸机目标配好两处头文件目录。"
chapter: 2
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

# RV64 内核里，哪些 C++ 头文件还能用？

[上回咱们让内核自己关了机](../ch01-boot/08-shutdown.md)。关机以前笔者还想找块地方，存上 512 个 64 位的整数。因为待会儿咱们要反复用这块内存，笔者就想到了平常写 C++ 时常用的 `std::array`。下回再用的时候，咱们调用一下 `fill` 就能把整块填成同一个数了。

结果笔者连定义数组的那一行都没编译到，Clang 就说找不到 `array` 了。可上回咱们明明用过 `<stdint.h>` 呀！

## 同一个 clang++，怎么换了个目标就找不到了

咱们接着用 WSL 里的 Ubuntu。请您把[第一站第八篇能自己关机的工程](../ch01-boot/08-shutdown.md)留在 `~/cppos-lab/mine`，那里的 `build` 也不用删。如果您还做了[第九篇的清零实验](../ch01-boot/09-boot-lab.md)，这回咱们不用实验里改过的内核。眼下咱们在工程外面试一小段 C++23 代码。

```bash
mkdir -p ~/cppos-lab/lab
cd ~/cppos-lab/lab
nano headers.cpp
```

请您敲入下面这几行。除了 `<array>`，笔者还多带了一个 `<memory>`。等咱们写到自动归还内存的时候，里面的 `std::unique_ptr` 就派上用场了。眼下咱们只试试编译器能不能读懂它。

```cpp
#include <array>
#include <memory>

using Words = std::array<unsigned long, 512>;
static_assert(sizeof(Words) == 4096);
extern "C" unsigned long first(const Words& words) {
    return words.front();
}
```

咱们在 64 位 Linux 和下面选用的 RV64 调用约定下做实验，两边的 `unsigned long` 都占 8 字节。`Words` 是这个数组类型的别名。咱们让编译器用 `static_assert` 核对整个数组占多少字节，`first` 做的事就更简单了，返回数组里的头一个数。您按 `Ctrl+O` 再按回车保存了文件，按 `Ctrl+X` 就能退出了。

如果您按第一站的办法在 Ubuntu 24.04 里装了 LLVM 20，每次新开终端都请您重新选一下工具。您要是沿用自己验证过的版本，下面设置 `PATH` 的一行就不用敲了。

```bash
cd ~/cppos-lab/lab
export PATH="/usr/lib/llvm-20/bin:$PATH"
command -v clang++ ld.lld llvm-nm
clang++ --version
clang++ -std=c++23 -fsyntax-only headers.cpp
```

咱们用了 `-fsyntax-only`，编译器检查完源程序就停了。既然咱们没让它链接，当然也用不着写 `main`。如果您在这一步就遇到了找不到 `array` 的报错，请按[第一站的安装步骤](../ch01-boot/01-first-boot.md)补齐 `build-essential` 和 Clang。等您能在 Ubuntu 本地编译了，咱们再换成 RV64 目标试试。

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -ffreestanding -fno-exceptions -fno-rtti -std=c++23 -O2 \
    -fsyntax-only headers.cpp
```

笔者用 Clang 23.1.7 做实验，下面摘的是第一行诊断里文件名以后的部分和出错的地方。

```text
headers.cpp:1:10: fatal error: 'array' file not found
    1 | #include <array>
      |          ^~~~~~~
1 error generated.
```

您如果已经装过一套 RISC-V 裸机工具，说不定连这回的编译也通过了。咱们不妨在 `-fsyntax-only` 前面添个 `-v`，再看 `#include <...> search starts here:` 后面的目录，就知道这回 Clang 往哪儿找了。

第一站咱们给 Clang 指定了 `--target=riscv64-unknown-elf`，编译器就知道该生成哪种处理器的指令了。靠它自己随附的部分头文件，咱们在这里用上了 `<stdint.h>`。可这不等于 Clang 还附了一套给这个目标用的 C++ 标准库。您看 Clang 的交叉编译说明，选目标和找目标所需的头文件是分开讲的。<RefLink :id="1" preview="Clang 指定目标以后，到哪里找目标所需的头文件和库。" />

## 咱们从哪儿取这两个头文件

第一站咱们只让 Git 取出了 `ch01-boot`。请您在原来那个仓库里把取出的范围扩大到整个 `cppos` 目录。后面几站咱们还会回来对照代码。

```bash
cd ~/cppos-lab/source
git sparse-checkout add code/volumn_codes/vol8-labs/cppos
```

如果您下载的就是完整仓库，上面两行就不用敲了。仓库已经放在 `~/cppos-lab/source` 的朋友，下面建链接的命令也可以跳过去。

要是您把完整仓库放在了别处，咱们就在**完整仓库的根目录**打开终端。请您确认 `~/cppos-lab/source` 还不存在，咱们再输入下面两行。以后您从 `source` 走进去，看到的就是原来的仓库。

```bash
mkdir -p ~/cppos-lab
ln -sT "$PWD" "$HOME/cppos-lab/source"
```

咱们要用的脚本叫 `prepare-headers.sh`。请您在 Ubuntu 里装上下载用的 `curl` 和解压用的 `zstd`。脚本用普通用户的身份跑就行了。

```bash
sudo apt update
sudo apt install curl zstd
cd ~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos
bash prepare-headers.sh
```

您会看到脚本下载了一个名字里带着 `x86_64` 的 Arch Linux 软件包。咱们在 Ubuntu 里要安装 Arch 的编译器吗？不用。笔者只取了包里 `usr/riscv64-elf/include/c++/16.2.0` 下面的文件。咱们用的是 GCC 的 C++ 标准库（libstdc++）给裸机准备的头文件，编译程序的还是刚才的 Clang。

脚本会拿下载文件的 SHA-256 校验值跟脚本里给出的值比较。等您看到了校验成功的消息，别漏了末尾一行 `export`。明明脚本都知道头文件放在哪儿了，怎么还要咱们自己敲一遍？因为刚才运行脚本的是另一个 Bash 进程，咱们当前的终端可没跟着改环境变量。请您在这里执行一次：

```bash
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
ls "$CPPOS_RV64_CXX_HEADERS/array" "$CPPOS_RV64_CXX_HEADERS/memory"
ls "$CPPOS_RV64_CXX_HEADERS/riscv64-elf/rv64imac/lp64/bits/c++config.h"
```

咱们再运行同一个脚本，它会复用已经下载好的包，校验通过了再解压。如果您遇到校验失败，请看报错指向的文件。要是 `~/cppos-lab/toolchain` 里已有同名的损坏压缩包，请您把损坏的包改名留作检查。这样咱们再运行脚本时就会重新下载了，校验的几行可得留着。

## 头文件明明在上面，怎么还要往下找那么深

请您对照一下刚才两行 `ls` 用的路径。咱们在版本号那层目录里就找到了 `array`，可它间接用到的 `bits/c++config.h`，咱们还得按指令集和调用约定挑一份。笔者选的是 `rv64imac` 下面的 `lp64`，跟刚才命令里的 `-march` 和 `-mabi` 对应。咱们给 `-isystem` 写的是能从下面找到 `bits` 的目录，所以要停在 `lp64`。

```bash
cd ~/cppos-lab/lab
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -ffreestanding -fno-exceptions -fno-rtti -std=c++23 -O2 \
    -isystem "$CPPOS_RV64_CXX_HEADERS" \
    -isystem "$CPPOS_RV64_CXX_HEADERS/riscv64-elf/rv64imac/lp64" \
    -c headers.cpp -o headers.o
llvm-nm headers.o
```

这回笔者拿到了目标文件。因为咱们给函数写了 `extern "C"`，在符号表里直接就能找到它的名字。

```text
0000000000000000 T first
```

您留意一下这回的 `-c`。刚才咱们只检查语法，现在手里多了一个目标文件，可咱们还没把它链接成内核。比如咱们给一大块内存填零，Clang 有可能生成一次对 `memset` 的调用。到时候即使头文件全都找到了，链接器也得找着这个函数的实现才行。<RefLink :id="2" preview="Clang 在独立环境里仍可能调用哪些字节操作函数。" />

::: warning 别把这两处路径加到所有 C++ 程序里
您要是把它们写进全局的 `CPLUS_INCLUDE_PATH`，连开头那个 Linux 程序也可能去读裸机的配置。咱们只在编 RV64 的 C++ 代码时加上两处 `-isystem`。
:::

咱们编过了 `array`，是不是就能确定这套头文件和编译器配得上了？笔者在 Arch WSL2 里解出了 Ubuntu 24.04 的 Clang 18.1.3，给它配的也是上面 GCC 16.2.0 的裸机头文件。等编到第三站用 `std::span` 的地方，笔者在 `bits/stl_iterator.h` 里读到了下面的报错：

```text
error: member access into incomplete type 'const __normal_iterator<unsigned char *, __iter_tag>'
```

您要是也遇到了同样的错误，就不用再给 `-isystem` 添目录了。编译器都已经读到头文件里的代码了，咱们得检查实际用的是哪个版本。笔者保留了同一套裸机头文件，换用 Ubuntu 软件包里的 Clang 和 LLD 20.1.2 就编过了。请您按[第一站的安装说明](../ch01-boot/01-first-boot.md)补齐配套的工具，重新执行本篇开头的 `export PATH`，再分别试一下 Linux 和 RV64 的编译命令。您不用改标准库里的代码。

等咱们把 Linux 测试接进来，CMake 才会在第一次配置 `build-02` 的时候记下 `CPPOS_RV64_CXX_HEADERS` 指定的目录。眼下咱们还没动 `mine` 里的工程。请您收好刚才写的实验程序，[下一篇咱们把 512 个整数放进内核的一页里](./02-page.md)，看看占够 4096 字节还差什么。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="LLVM" title="Cross-compilation using Clang" url="https://clang.llvm.org/docs/CrossCompilation.html" />
  <ReferenceItem :id="2" author="LLVM" title="Clang Compiler User’s Manual: Freestanding Builds" url="https://clang.llvm.org/docs/UsersManual.html#freestanding-builds" />
</ReferenceCard>

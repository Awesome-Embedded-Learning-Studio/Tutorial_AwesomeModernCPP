---
title: "已经能按名字启动程序了，咱们还要目录做什么？"
description: "从第九站查找 hello 的代码出发，给内核设计一份只保存程序名、借用 ELF 字节的内存目录。"
chapter: 10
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

# 已经能按名字启动程序了，咱们还要目录做什么？

假如笔者现在请您给咱们的操作系统写一个 `ls`，把可以启动的程序都列出来，您打算到哪里去找这些名字？

您要是还记得 `Spawn("hello")`，大概会觉得笔者把这件事情说复杂了。上回咱们只给了一个名字，连 `hello` 的第一条指令放在哪里都没告诉内核，内核不也把程序跑起来了吗？咱们把当时用来找程序的 `kPrograms` 从头到尾读一遍，读到哪个名字就把它打印出来嘛。

要是咱们只做 `ls`，笔者也打算这么写。可下一站咱们还要让用户把一段话存成文件。假如您给文件取名叫 `hello`，下回咱们再执行 `Spawn("hello")`，内核找到的究竟是什么？咱们当然可以给普通文件另开一张表，可这么一来，往后每加一种按名字办的事情，咱们都得想一遍查找的次序，还得考虑两边同名了怎么办。

笔者想趁现在只有程序的时候，把**什么名字能用，哪个名字已经有人用了**这两件事情交给同一个对象去管。咱们还可以顺便做个小实验，给两个不同的名字登记同一份程序，再改掉登记时用的那串字符，看看究竟改动了什么。

## 找一下上回的 hello

请您打开 WSL 的 Ubuntu 24.04，回到第九站写完的工程。咱们用原来的代码生成一次内核，不过这回把构建目录换成 `build-10`。等咱们改动了源码，您还有上一站的构建结果可以比较。每次新开终端都请您重新敲一遍下面的两行 `export`，咱们用的还是第一站装好的 LLVM 20。编译 C++23 的活儿照旧交给 Clang。

要是您自己指定了 OpenSBI 固件，咱们新建 `build-10` 时也得给配置命令加上 `-DCPPOS_SBI`，等号后填上回用的绝对路径。以后您要是直接敲 QEMU 命令，记得把 `-bios default` 里的 `default` 换成同一个绝对路径。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
grep -nE 'find_image|kPrograms' kernel/core/dispatch.cpp
grep -E 'hello|kPrograms|quad 0' build-10/kernel-programs/images.S
```

要是测试都通过了，您却没在终端里看到 `mark: running`，那是因为终端上只说哪一项通过了，咱们还得到串口记录里看看它有没有插在 `busy` 的两次打印之间。看完您按 `q` 就能回到命令行了。

```bash
less build-10/kernel.elf.serial.log
```

如果配置的时候就提示检查头文件，咱们得看看刚才给的目录里能不能找到 `memory`：

```bash
ls "$CPPOS_RV64_CXX_HEADERS/memory"
```

等您改正了路径，咱们再配一次。这回咱们把路径直接交给 CMake，换掉它原来保存的值。您要是手动指定了固件，还用上面的绝对路径。

```bash
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON \
    -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
```

要是您刚才重新配过了，记得从上面的构建命令开始再跑一遍。咱们回到查 `images.S` 的输出，看看 `name_hello` 后面写了什么。笔者略过了带有本地绝对路径的一行，您那里应该还能看到 `data_hello:`。紧跟着它的就是 `.incbin`，后面写着 `hello.elf` 的路径。

```asm
name_hello: .asciz "hello"
end_hello:
```

您在 `data_hello` 和 `end_hello` 之间找不到一长串数字，因为 `.incbin` 已经替咱们把 `hello.elf` 的字节原样放进去了。请您再往下找到 `kPrograms:`，看看咱们给 `hello` 留了哪几个数：

```asm
.quad name_hello, data_hello, end_hello - data_hello
```

请您打开 `kernel/process/program.hpp`，把 `Program` 的成员跟刚才那一行对着看。咱们用第一个 8 字节存名字的地址，剩下的 16 字节正好填进 `Image`。您要找 `Image` 的定义，咱们就去看 `kernel/process/elf.hpp`。笔者把它也放在下面了，咱们不用往工程里再写一份。

```cpp
struct Image {
    const unsigned char* data;
    size_t               size;
};

struct Program {
    const char* name;
    Image       image;
};
```

咱们在 RV64 上读到的这 24 字节里，连 `hello` 的那个 `h` 都没有。您得沿着 `name` 指向的地址去读才看得到它。要读 ELF 文件开头的 `0x7f`，咱们又得沿着 `image.data` 去读了。那最后一项怎么是个减法？您看 `end_hello` 标的是文件最后一个字节的下一个地址，减去 `data_hello` 标出的起始地址，汇编器就算出了文件的字节数。

您可能还记得，ELF 文件中间可以有好多值为零的字节。假如咱们也把它当字符串读，恐怕连文件头都读不完就停下来了。所以咱们只给名字用 `.asciz`，让汇编器在名字的末尾补一个零。至于用 `.incbin` 放进来的文件，咱们就照着刚才算出来的长度读。<RefLink :id="1" preview="汇编器用 .incbin 原样包含文件中的字节。" />

现在请您往回看 `kernel/core/dispatch.cpp`。第九站的 `find_image` 从 `kPrograms` 的第一行出发，碰到同名的程序就返回了。要是一直没找到呢？咱们在生成的汇编末尾补了 `.quad 0, 0, 0`，循环一读到 `name` 是空指针就停了。您可别把它跟 `hello` 后面的零弄混了，字符串里的零只结束一个名字。

笔者挺喜欢这个小函数，十几行就把名字找出来了。您不妨在纸上连续写两行 `hello`，让第一行的地址指向 `hello.elf`，第二行的地址指向别的程序。原来的查找走到第一行就返回了，咱们永远也查不到第二行。可咱们刚才打算写的 `ls` 要是从头打印到尾，偏偏又会打印两个 `hello`。

## 那就让内核在开机的时候问一次

咱们把原来的表留下来。因为编译的时候，咱们已经在构建脚本里写好了哪些用户程序得放进内核，每个文件也都有了确定的路径。等内核运行起来了，咱们再把 `kPrograms` 里的程序逐个登记。要是遇见了第二个 `hello`，内核就不肯往下走了，咱们可以直接追到制作镜像的地方去改，省得等某个用户程序跑错了才发现。

您可能要问，这样岂不是凭空多了一张表，还得把每个名字查两遍？确实多占了一点内存。咱们开机登记的时候要查重，以后每次启动的时候还得查找。笔者连查找的算法都没换，咱们还是从第一项开始挨个儿比名字。好处是往后咱们要问“这个名字有没有人用”，再也不用知道汇编是怎样在表尾补零的了。等下一站能存自己的文件，登记过的程序名也有地方可以查了。

咱们给这个放在内存里的目录取名叫 `RamFs`。平常您在 Ubuntu 里敲 `ls /usr/bin`，得从根目录下的 `usr` 找到它下面的 `bin`。咱们把这两级都省了，所有的名字都放在同一个目录里。这就是您常听到的扁平目录。您看咱们把 `hello` 写在了 `user/commands` 里，`busy` 却写在了 `user/diagnostics` 里。哪怕源码放在不同的目录，咱们编进内核的程序也不能重名。

> 您要是查到了 Linux 的 ramfs，会看到内核怎样利用缓存保存文件和目录项的介绍。咱们写的 `RamFs` 小得多，用的也只有内存。咱们在写类的时候就定好了目录的大小，它也就用不着随着文件增多而不断向页池申请内存了。笔者把 Linux 的原文放在文末，您可以对比着看。<RefLink :id="2" preview="Rob Landley 介绍 Linux ramfs 如何使用页缓存和目录项缓存。" />

## 一个名字到底能写几个字母

请您在 `mine` 里新建 `kernel/fs`。咱们把容量写到 `fs_config.h` 里，稍后进程表也得来这里取名字的长度。

```bash
cd ~/cppos-lab/mine
mkdir -p kernel/fs ~/cppos-lab/lab
nano kernel/fs/fs_config.h
```

```cpp
#pragma once

#include <stddef.h>

namespace fs {
inline constexpr size_t kNameSize     = 16;
inline constexpr size_t kMounts       = 16;
inline constexpr size_t kListCapacity = kMounts * kNameSize;
}
```

请您按 `Ctrl+O`、回车保存，再按 `Ctrl+X` 就退出了。这里的两个 `16` 恰好一样大，笔者建议您给它们各带一个单位。咱们给一个名字留了 16 **字节**，扣掉结尾的 `\0`，能写的就只剩 15 个可见的 ASCII 字符了。而 `kMounts` 管的是目录能放多少个程序，咱们给它留了 16 **项**。将来您想多放几个程序，改第二个数就行了。

那咱们要把所有名字排成一行，得准备多大的数组呢？您拿两个最长的名字试试。光字母就占了 30 字节，还得算上中间的一个空格和末尾的一个零。咱们还是用了 32 字节，跟原来两个名字各带一个零的时候一样。您再添一个名字试试，原来末尾的零换成了空格，新添的名字后面照旧留一个零。所以咱们把前两个数乘起来就得到了 `kListCapacity`。等写 `ls` 的时候咱们再看看，目录写到哪儿就停了，剩下的那个零又该由谁来补。

接下来请您新建 `kernel/fs/ramfs.hpp`，写入下面的类定义。内核用的是 `public` 里的几个函数，至于目录里面到底放了什么，咱们看 `private` 里的 `Entry` 就知道了。

```cpp
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

class RamFs {
public:
    [[nodiscard]] bool  mount(const char* name, Image image);
    [[nodiscard]] Image find(const char* name) const;
    [[nodiscard]] int   list(char* data, size_t capacity) const;

private:
    struct Entry {
        char  name[fs::kNameSize];
        Image image;
    };

    [[nodiscard]] static bool valid_name(const char* name);
    [[nodiscard]] size_t      index_of(const char* name) const;
    Entry&                    append(const char* name);

    Entry  entries_[fs::kMounts]{};
    size_t count_        = 0;
    size_t listing_size_ = 0;
};
```

## 为什么只给名字留了数组

咱们把 `Entry` 跟前面的 `Program` 比一下。您看原来的 `name` 是个指针，现在它自己有地方放字符了。假如您拿一个数组填上 `hello` 交给 `mount`，等登记完了又把同一个数组改成 `ps`，前一个名字会跟着变吗？只要咱们在登记的时候把字母复制进 `Entry`，目录里保存的就还是 `hello`。笔者说目录拥有名字，说的就是这件事。

但是您再看 `image`，这里怎么还是个指针加一个长度呀？因为 ELF 的内容已经随内核一起装进内存了。只要内核还在用咱们的目录，原来那段只读的内容就一直在。咱们完全可以只存它的地址和长度，要装程序的时候再去那里读。这就是咱们说的借用。您要是给同一份 ELF 取两个名字，目录里多占了一项，而内存里的 ELF 依然只有一份。

::: warning
要是您在函数里临时建一个字节数组，把它的地址交给 `mount`，出了函数再去启动，咱们就有麻烦了。C++23 里普通局部数组的存储期到所在块结束就到头了。您把指针写成 `const unsigned char*`，只是说咱们不能通过它改字节，数组的存储期可不会跟着延长。<RefLink :id="3" preview="C++ 的自动存储期与静态存储期。" />
:::

咱们不着急给几个函数写定义。笔者想请您在 Ubuntu 上试试，复制名字和复制指针到底有什么区别？咱们把实验写在这里：

```text
~/cppos-lab/lab/entry.cpp
```

为了不把 `private` 改成 `public`，笔者在实验里单独写了个和 `Entry` 一样的小结构，顺便也让编译器看看刚写完的头文件能不能用。

```cpp
#include <cstdio>
#include "kernel/fs/ramfs.hpp"

struct Sample {
    char  name[fs::kNameSize];
    Image image;
};

int main() {
    static constexpr unsigned char kBytes[] = {0x7f, 'E', 'L', 'F'};
    Sample a{"hello", {kBytes, sizeof(kBytes)}};
    Sample b = a;
    a.name[0] = 'H';
    std::printf("%s %s, same bytes: %d\n", a.name, b.name, a.image.data == b.image.data);
    std::printf("entry: %zu, directory: %zu\n", sizeof(Sample), sizeof(RamFs));
}
```

要是您留着第一站的实验，`lab/entry` 已经是个目录了。咱们给可执行文件另取个名字叫 `ramfs-entry`，原来的目录不用动。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
clang++ -std=c++23 -I. ../lab/entry.cpp -o ../lab/ramfs-entry
../lab/ramfs-entry
```

笔者在 64 位 Linux 上得到的是：

```text
Hello hello, same bytes: 1
entry: 32, directory: 528
```

您看，咱们改掉了 `a` 里的第一个字母，`b` 的小写字母还在，两个地址比较的结果却是相等的。第二行的 `528` 又是怎么来的？咱们拿每项的 32 字节乘以 16，再加上两个各占 8 字节的计数，正好就是笔者这次量到的目录大小。您可别把这个数当成所有 C++ 平台的规定，更别把那几份 ELF 的大小也加进来。

那咱们留的两个计数各自数什么呢？等您登记了 `hello` 和 `ps`，`count_` 数的是这两项，而 `listing_size_` 数的是 `hello ps` 占的 8 个字节，连中间的空格也算进去了。要是您又拿着 `hello` 来登记一次，笔者希望两个数都原样保留。咱们[下篇写 mount](./02-mount.md)，专门拿失败的那一次登记试一试。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="GNU Binutils" title="Using as: .incbin" url="https://sourceware.org/binutils/docs/as/Incbin.html" />
<ReferenceItem :id="2" author="Rob Landley" title="Ramfs, rootfs and initramfs" url="https://docs.kernel.org/filesystems/ramfs-rootfs-initramfs.html" />
<ReferenceItem :id="3" author="cppreference" title="Storage duration and linkage" url="https://en.cppreference.com/w/cpp/language/storage_duration.html" />
</ReferenceCard>

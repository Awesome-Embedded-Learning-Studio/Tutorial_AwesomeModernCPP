---
title: "目录里能放程序了，数据文件还没有地方存"
description: "在 Ubuntu 上给第十站的目录登记一段会变的内容，辨认目录复制了什么，再决定新文件该放在哪里。"
chapter: 11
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

# 目录里能放程序了，数据文件还没有地方存

笔者想请您往[上回写的目录](../ch10-ramfs/index.md)里加一个叫 `note` 的文件。咱们写进去三个字母 `abc`，等写文件的函数返回了，您再去读它。您大概已经想到一个办法了，咱们给 `mount` 传一个名字，再给它一段内存的地址和长度不就行了？上回咱们给 `hello` 登记的时候就是这么干的呀。

的确能登记。笔者还想再试一下，假如写完了文件，咱们继续拿原来那个数组干点别的事，改了头一个字母，目录里的内容该不该跟着变？

## 咱们把写文件的人和读文件的人分开

咱们暂时不改内核。您打开 WSL 的 Ubuntu 24.04 终端，咱们从上回留下的手写工程开始。下文的路径都从这个工程往下找，命令都在 Ubuntu 的提示符后面敲。咱们换一个构建目录，这样您还能随时查看上一站的串口记录。

如果您上回自己指定了 OpenSBI 固件，咱们换了构建目录就得重新告诉 CMake 去哪儿找它。请您在 `cmake -S` 那行末尾再加上 `-DCPPOS_SBI=`，等号后面填固件的绝对路径。后面咱们在实验副本里新建构建目录时也得再填一回。您一直用默认固件的话，直接用下面的命令就行。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
cmake -S . -B build-11 -G Ninja -DBUILD_TESTING=ON
cmake --build build-11 --target check
```

咱们还没写新代码，您应该能在测试里找到上回的 `host.ramfs`，还有负责启动内核的 `rv64.kernel` 和 `rv64.kernel_ubsan`。如果您找不到 `host.ramfs`，就看看 `test/CMakeLists.txt` 里的测试名单是不是漏了 `ramfs`。要是配置的时候就报错，提到的是 `CPPOS_RV64_CXX_HEADERS`，请您用 `ls "$CPPOS_RV64_CXX_HEADERS/memory"` 看看文件在不在。CMake 会把第一次配置用的路径存下来，您改了环境变量以后，可以在刚才的配置命令末尾再加上 `-DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"`。

咱们只想看看 `mount` 干了什么，难道每回都得把整个操作系统启动起来吗？上回咱们已经把目录写成了能在 Ubuntu 上单独编译的 C++ 类，正好省了这番工夫。请您在下面的实验目录里新建一个小程序，咱们把它跟内核代码分开放。

```bash
mkdir -p ~/cppos-lab/lab
cd ~/cppos-lab/lab
nano borrow.cpp
```

您把这段 C++23 敲进去。咱们把数组放在 `main` 里，调用 `remember` 的时候把它交进去，等 `remember` 返回了，咱们还能接着用这个数组。笔者特意这样安排，因为咱们待会儿还得改它。

```cpp
#include <cstdio>

#include "kernel/fs/ramfs.hpp"

bool remember(RamFs& files, char* name, unsigned char* text)
{
    return files.mount(name, {.data = text, .size = 3});
}

int main()
{
    RamFs files;
    char name[] = "note";
    unsigned char text[] = {'a', 'b', 'c'};
    if (!remember(files, name, text)) {
        return 1;
    }
    name[0] = 'v';
    text[0] = 'X';
    const auto image = files.find("note");
    if (!image.data || image.size != 3) {
        return 2;
    }
    std::printf("same address: %d\n", image.data == text);
    std::printf("note: %c%c%c\n", image.data[0], image.data[1], image.data[2]);
    std::printf("vote found: %d\n", files.find("vote").data != nullptr);
}
```

如果您用的是 `nano`，请您按 `Ctrl+O` 再回车保存，接着按 `Ctrl+X` 就退出了。咱们用 Ubuntu 自己的编译器把这个小程序和目录的实现编在一起，`-I` 后面的路径是让编译器从咱们的工程根目录找头文件。这里可别加上编译 RISC-V 程序的 `--target`，要不然待会儿 Ubuntu 就没法直接跑它了。

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine borrow.cpp ../mine/kernel/fs/ramfs.cpp -o borrow
./borrow
```

笔者这里得到的是：

```text
same address: 1
note: Xbc
vote found: 0
```

您看，咱们给两个数组的第一个字母都动了手脚，结果文件名还是原来的 `note`，里面的 `a` 倒是变成了 `X`。要是您的程序什么也没打印就退出了，您紧跟着敲 `echo $?`。咱们在 `remember` 失败时返回了 1，而查不到原名或者长度不对就返回 2。您看看自己有没有顺手把 `find("note")` 改成 `find(name)`，这个时候 `name` 里已经写着 `vote` 了。

## 目录里究竟留了什么

咱们回到 `~/cppos-lab/mine`，请您打开 `kernel/fs/ramfs.cpp`，找到上回写的 `RamFs::append`。上回咱们每登记一个名字，都要在 `entries_` 里找一个新的位置。这个位置上的一条记录，咱们叫它目录项。您看下面这个循环，等它走完了，目录项里已经有了自己的一份名字。

```cpp
RamFs::Entry& RamFs::append(const char* name) {
    auto&  entry = entries_[count_++];
    size_t i     = 0;
    while (name[i] != '\0') {
        entry.name[i] = name[i];
        ++i;
    }
    entry.name[i] = '\0';
    listing_size_ += i + (count_ > 1 ? 1 : 0);
    return entry;
}
```

那内容呢？您再往下看第十站 `mount` 里那句 `append(name).image = image;`。咱们可以把 `kernel/process/elf.hpp` 里的 `Image` 打开对照一下。它的成员只有地址和长度，哪儿有存放 `abc` 的数组？咱们把地址复制了一份，两边拿着的地址当然一样。刚才第一行打印出来的 `1`，就是咱们拿 `image.data` 跟 `text` 比较的结果。

笔者这里用了个有点讨巧的例子。咱们本来跟 `mount` 约好，交给它的东西一直有效，而且内容不再变。这回咱们故意从原来的数组动了一个字节，好让您看到目录还在用哪份内容。`Image` 给出来的是指向只读字节的指针，咱们不能经由这个指针去改字节。可是原来的 `text` 就是个普通数组，咱们在 `main` 里照样能改它。

您还可以顺手把 `text[0] = 'X';` 注释掉再编一次。咱们这回应该读到 `abc`，两个地址却依然相同。光凭读到了原文，咱们还真分辨不出来目录有没有替咱们保存一份。

::: warning
您别为了把实验做得更彻底，就把 `text` 搬到 `remember` 的函数体里，再让 `main` 去读那块地方。函数返回时那个普通局部数组的生存期就结束了，咱们再从原地址取字节，拿到什么都说明不了目录保存得对不对。
:::

咱们平常说的目录，至少得帮咱们从名字找到文件。您要是看过 Unix 的目录，会看到名字旁边经常放的是一个编号，拿着这个编号才能找到记录长度等信息的结构，您常见的 inode 说的就是它。咱们这里总共才几十个名字，笔者索性把长度和找内容需要的信息一起留在目录项里。您不需要再做一张存放 inode 的表，也不用为了这个例子写一个硬盘驱动。<RefLink :id="1" preview="目录怎样把文件名对应到文件的记录。" />

## 在 Ubuntu 上给同一份文件起两个名字

笔者想在这里岔出去一小会儿。既然咱们已经坐在一台能正常读写文件的电脑前面了，您不妨看看 Ubuntu 怎么处理名字和内容。刚才笔者说咱们自己的目录项里可以直接放长度，那别人为什么还要把长度放到另一个地方呢？

请您在 Ubuntu 终端里进到 `lab`，咱们另外建个空目录。笔者用 `mktemp -d` 让系统给目录取个没用过的名字，后面的 `>` 会在这个目录里建文件。您确认 `pwd` 打印的路径末尾有 `names.` 和一小段随机的字符以后，咱们再往里面写。

```bash
cd ~/cppos-lab/lab
names=$(mktemp -d "$PWD/names.XXXXXXXX") && cd "$names"
pwd
```

```bash
printf 'abc' > note
cp note copy
ln note other
ls -li note copy other
```

您大概已经用惯了 `cp`，咱们用它给 `note` 做了一份副本。可您看后面的 `ln` 没带 `-s`，咱们只是给已有的文件再起个名字 `other`。这就是咱们常说的硬链接。您看 `ls` 的输出，最左边的数就是刚才提到的 inode 编号。您和笔者各自在自己的目录里做，得到的数可不一定相同，咱们只比较眼前几行里的数。<RefLink :id="2" preview="同一个文件系统里的两个硬链接指向同一个 inode。" />

现在您应该能看出 `other` 跟 `note` 用了同一个编号，而 `copy` 另有一个编号。咱们再从权限那一列往右挪一列，您能看到前两者的链接数都是 2。要是只看文件的长度，眼前三个名字旁边写的却都是 3。光读内容的话，咱们现在也分不出来 `other` 和 `copy` 有什么不同。<RefLink :id="3" preview="ls 的 -i 显示编号，-l 显示链接数和长度等信息。" />

请您对着 `other` 写一个字母，然后从刚才没有动过的名字去读。咱们不用编辑器做这一步，因为有的编辑器保存时会另写一个临时文件，再拿它替换您打开的名字。笔者在这里就用终端里的重定向，把原来的文件缩到零字节再写入。

```bash
printf 'Z' > other
ls -li note copy other
od -An -tc note
od -An -tc copy
```

这回您从 `note` 读到的应该是 `Z`，从 `copy` 读到的还是 `a b c`。这里 `od` 为了让您看清楚各个字符，在显示的时候留了间隔，咱们写进文件的内容可没有空格。您再看看 `ls` 里面文件的长度，`note` 和 `other` 都变成 1 了，而 `copy` 仍然是 3。

假如咱们在每个名字旁边各存一份长度，那刚才往 `other` 里写一个字母的时候，除了把它旁边的 3 改成 1，还得找到同一个文件的另一个名字 `note`。要是您把 `note` 放在另外一个目录里呢？咱们总不能为了改一个字母就跑遍所有目录吧。把长度放在两边共同找到的记录里，咱们改一回就够了。

您再回过头来看咱们在 `borrow.cpp` 里写的实验。假如咱们分别给 `mount` 传两个不同的名字，让它们指向同一个数组的开头，改动原数组的时候，两边查出来的内容也会一起变。那是不是就有硬链接了？您试着给第二次登记传一个不同的长度就知道了。咱们的目录把长度各存了一份，压根不知道两个名字之间有什么关系。

笔者倒不打算让您现在就给内核加上 `ln`。接下来咱们只准一个可写文件用一个名字，改这个文件的时候也就只需要改一处长度。您以后想让它支持多个名字，今天的小实验就能告诉咱们，为什么长度得跟着文件走而不能各存各的。咱们离开这个练习目录就好，等会儿要看的 `hello` 还在手写工程里面。

## 上回为什么一直好好的

咱们在 Ubuntu 里打开刚才构建出来的汇编文件，看看 `data_hello` 后面放了什么。您用 `less` 的话，按 `/` 输入要找的字，回车就能跳过去了。看完您按 `q` 回到终端。

```bash
cd ~/cppos-lab/mine
less build-11/kernel-programs/images.S
```

您看 `data_hello:` 后面的 `.incbin` 指向编好的 `hello.elf`，紧跟在文件末尾的就是 `end_hello:`。汇编器把文件内容原样放进来了，咱们也就有了这段字节的起点和终点。您再往下找到 `kPrograms:`，就能看见咱们用起止地址的差算出了程序有多长。您机器上的完整路径会跟笔者不一样，认准末尾的程序名就行。

您再到 `kernel/core/dispatch.cpp` 里找 `mount_programs`。咱们开机时沿着 `kPrograms` 往下走，每回都给 `files_.mount` 一个现成的名字和映像。以后咱们让 `hello` 跑多少回，哪怕每回都把进程的页收了回来，打包进内核的 `hello.elf` 也还在。下次咱们再启动 `hello`，装载程序照样能从原来的地址读到它。笔者何必再给目录复制一份那么大的 ELF 呢？

可要是换成 `write` 这个即将写出来的用户程序，情况可就反过来了。咱们把 `note hello from RAM` 交给它，装入程序的时候，参数放到了这个进程的用户栈上。您还记得咱们等子进程退出以后要干什么吗？咱们得把它用过的页还回去呀。下回 `cat` 启动的时候，说不定正好拿到了刚才那几页，里面放的却已经是 `cat` 自己的东西了。

就算咱们暂时不回收那些页，笔者也不能把用户交来的数字直接填到 `Image::data` 里。上回咱们给两个进程用过同一个虚拟地址，各自看到的东西可以不同。等轮到 `cat` 来读的时候，您让内核拿着 `write` 的地址去查谁的页表呢？咱们得趁写文件的进程还在，照着它的页表把内容取出来。

## 这几个字跟谁一起消失

笔者想把刚才那个 `main` 再改一下。假如咱们在 `remember` 里面另开一个临时数组，把 `abc` 的副本交给 `mount`，您觉得问题解决了吗？这回原主人的确改不动副本了，可等 `remember` 返回了，副本也没了。咱们得找一个至少能活到 `cat` 来读的时候还在的对象。

您打开 `kernel/core/dispatch.hpp`，能找到内核一直在用的 `RamFs files_`。开机登记程序的是它，`ls` 来列名字时用的也是它。咱们干脆给这个 `RamFs` 对象添上自己的数组。写文件的时候往里面复制，读文件的时候从里面取。哪怕 `write` 退出以后咱们才启动 `cat`，后者也能凭同一个名字读到前者写下的内容。

那咱们关机呢？您从 Ubuntu 启动两回 QEMU，第二回怎么又找得到 `hello`？因为咱们每次启动都把带有 `hello` 映像的内核重新装了进来。可 `note` 是上一次运行的时候才写进数组的，咱们没把数组里的内容写回 `kernel.elf`，也没往磁盘上存它的副本。关了模拟器再启动，您得重新写一回文件。板子上的普通易失内存断了电，同样不能指望它替咱们留着这些数据。

> 如果您接触过 Linux 的 `tmpfs`，大概也遇到过卸载以后文件就没了的情形。您可以翻翻内核文档，看看 Linux 怎么限制内存用量，又在什么条件下允许把页换出去。咱们在这里给每个文件固定留一小块地方，用不着再写换页的代码。<RefLink :id="4" preview="Linux 的 tmpfs 卸载后内容消失，也可以使用交换空间。" />

还有个挺容易看错的地方。等咱们整站写完了，您每次启动都会在串口上看到 `hello from RAM`。这可不能证明上回写的文件留到了这次，因为笔者安排了 `parent` 每回开机都重新写一遍。您要验证它有没有留下来，咱们得赶在 `parent` 第一次写入以前就去读。等咱们有了 `cat`，就能真的做一回这个实验了。

现在咱们回到 `~/cppos-lab/mine`，把上回的 `mount` 留给那些已经准备好的程序。下一篇咱们[在目录旁边开一块存储区](./02-storage.md)，再让刚才那个改了字母的数组来试一次。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="CS 537, University of Wisconsin–Madison" title="Directories" url="https://pages.cs.wisc.edu/~bart/537/lecturenotes/s25.html" />
<ReferenceItem :id="2" author="Linux man-pages" title="link(2)" url="https://man7.org/linux/man-pages/man2/linkat.2.html" />
<ReferenceItem :id="3" author="GNU Coreutils" title="What information is listed" url="https://www.gnu.org/software/coreutils/manual/html_node/What-information-is-listed.html" />
<ReferenceItem :id="4" author="Linux Kernel Documentation" title="Tmpfs" url="https://docs.kernel.org/filesystems/tmpfs.html" />
</ReferenceCard>

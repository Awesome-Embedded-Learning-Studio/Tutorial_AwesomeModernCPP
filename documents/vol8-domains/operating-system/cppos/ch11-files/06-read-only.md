---
title: "拿程序的名字存文件，目录拒绝写入"
description: "让 write 有意使用 hello 这个名字，检查退出状态、串口顺序和原映像，再调换登记次序验证重名规则。"
chapter: 11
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

# 拿程序的名字存文件，目录拒绝写入

上一回咱们让 `write` 新建了 `note`，再让 `cat` 把它[念了出来](./05-cat.md)。笔者现在只动一个地方，把要写的名字换成 `hello`。咱们已经有个叫 `hello` 的程序了，您还让父进程专门启动过它。您要是文件系统的作者，打算让这次保存怎么办？

您也许会想，既然程序的内容不能动，咱们就另外找一块地方存数据，照样给它取个 `hello` 的名字。原来的程序没动，用户也把文件写进去了。可笔者接下来调一句 `files.find("hello")`，您说咱们该把哪一份交回去？

## 咱们的查找函数只收一个名字

请您在 Ubuntu 终端里回到手写工程。要是您刚做完上回的二进制实验，请您尤其留意 `pwd` 的输出，咱们这一次要改的是 `mine` 里面的 `parent`。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
pwd
less kernel/fs/ramfs.cpp
```

您搜一下 `index_of`，看看前面写的循环。咱们从头找起，逐个比较两个名字里的字符，停下来的时候还得比一比两边的字符。要是存的是 `hello`，您给的是 `hell`，一边读到的还是 `o`，另一边已经到零了，所以咱们继续找。要是两边同时到了零，咱们就直接把下标交回去。至于后面还有没有同名的记录，咱们连看都没看。

假如咱们真往后面追加了一份同名文件，那您再来读，找到的还是前面的程序。那笔者把查找次序倒过来，从刚写的文件开始找，数据倒是读到了。可您再去 `kernel/core/dispatch.cpp` 看一眼 `Kernel::spawn`，原来启动程序找映像用的也是 `files_.find(name)`。咱们要是交给它几个字母，它从哪里装入 `hello` 的代码呀？

当然，您可以给程序单开一个目录，再给数据文件开个单独的目录。或者咱们让每个来查找的人都指明自己想要哪一种。可咱们现在的接口就得跟着改了。笔者打算把名字仍然放在一起，已经登记的名字就归原来的文件。程序占了名字，咱们连写一个空文件也不许。要是占用名字的是可写文件，您再写一遍就替换内容，用的还是原来的目录项。

这里笔者还想多提一句。咱们没给文件加一个表示能不能执行的权限位。您要是让 `Spawn` 去找普通文件，`find` 一样能给出它的地址和长度，随后才轮到装载程序检查它的内容能不能作为 ELF 装入。咱们这篇只管已经登记的程序能不能被同名写入改掉，别往外推成一套完整的执行权限检查。

## 让这回失败也算跑对了

您从 `less` 里按 `q` 退出来，咱们打开 `user/diagnostics/parent.cpp`。笔者想让 `parent` 接着上回的调用往下跑，等看见了 `note` 的内容，咱们再试试往 `hello` 里写 `denied`。您别急着在后面加代码，咱们回头看一下这个小函数。

```cpp
bool run_child(const char* name, const char* args = "", long expected = 0) {
    const long kPid = Spawn(name, args);
    return kPid > 0 && Wait(kPid) == expected;
}
```

您看 `mine` 里刚才写 `note` 和读 `note` 的那两次调用，咱们都没传第三个参数，`expected` 用的是默认值 0。您还记得上回在 `lab/cat-bytes` 副本里，咱们趁文件还没写就让 `cat` 去读吗？那回咱们特意写了 `run_child("cat", "note", 1)`。这次咱们也想等到一个 1，不过要等的是 `write`。

您翻一下 `write` 的 `Main`，保存失败的时候咱们返回了 1。要是您还用默认值，`Wait` 给了咱们 1，跟期望的 0 不等，`run_child` 就会返回 `false` 了。父进程跟着返回的也是 1，所以内核还要报 `initial process failed`。您看，本来是咱们想试的保护生效了，结果整次启动倒给判成了失败。

所以请您找到 `Print("directory ok\n");`，把从这一句开始到 `Main` 末尾的内容换成下面这样。前面等 `worker`、运行 `hello` 和检查目录的代码都留着，您也别把函数末尾的右花括号写两遍。

```cpp
    Print("directory ok\n");
    if (!run_child("write", "note hello from RAM") || !run_child("cat", "note") ||
        !run_child("write", "hello denied", 1) || !run_child("cat", "note")) {
        return 1;
    }
    Print("file round-trip ok\n");
    return 0;
}
```

您把第三回 `run_child` 单独念一遍。咱们要启动的程序仍然是 `write`，交给它的文件名才是 `hello`，要写进去的内容是 `denied`，预期子进程退出时交回来的是 1。要是咱们连 `write` 都没找到，`Spawn` 给的就是负数了，前面的 `kPid > 0` 就过不去。咱们并没有说只要哪里出个错就行。

可这里其实还有一种可能。您不小心把参数写成了 `"hello"`，漏掉了 `denied`，`write` 会怎么做？它在发现正文为空的时候也返回 1。假如咱们只让父进程核对退出状态，它可就分不清到底在哪儿出的错了。幸好上回写程序的时候，咱们给两条失败的路打印了不同的消息。

## 让串口测试也问一句

请您打开 `test/boot.cmake`，找到 `set(expected` 里的 `"directory ok"`。咱们从这里一直改到 `set(expected` 末尾的右括号，替换成下面的内容。后面从 `math(EXPR limit ...` 开始的代码都不用动。

```cmake
    "directory ok"
    "hello from RAM"
    "write: save failed"
    "hello from RAM"
    "file round-trip ok"
    "all processes reaped, free pages: 256")
```

咱们在测试里写了两次 `hello from RAM`，它会不会拿第一回找到的那句话又算一次？您顺着 `foreach(event IN LISTS expected)` 看下去。找到了要查的文字以后，咱们就算出它末尾后面的位置，再用 `string(SUBSTRING ...)` 把余下的文本取出来。下一回找的时候，前面已经用过的那句话就不在里面了。

您还可以留意一下，咱们这里查的是依次出现的几段文字，不用跟整行的内容完全相等。要是 `cat` 多输出了几个字母，碰巧里面也有咱们要的那段文字，咱们照样有可能看到测试通过了。所以检查文件的字节数和内容，笔者后面还要请 `host.ramfs` 帮忙。

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target check
tail -n 6 build-11/kernel.elf.serial.log
tail -n 6 build-11/kernel_ubsan.elf.serial.log
```

笔者这里普通内核的串口末尾是这样的：

```text
directory ok
hello from RAM
write: save failed
hello from RAM
file round-trip ok
all processes reaped, free pages: 256
```

如果您在这里看见的是 `usage: write NAME TEXT`，请您检查刚才给的参数。要是第一回 `hello from RAM` 以后就报了 `panic: initial process failed`，连保存失败的消息都没有，您可以去 `RamFs::write` 看看给 `external` 的判断还在不在。要是保存失败的消息有了，您却没看到第二回 `cat` 的输出，咱们再回头看是不是漏给了 `run_child` 最后那个 1。

::: warning
您别为了让测试通过，就从 `test/boot.cmake` 里删掉那句带 `failed` 的消息。咱们在这里就是要它出现，而且得出现在两次读文件之间。哪怕报了同样的退出状态，少了这句话，咱们也没法确认程序走到了调用 `Save` 的地方。
:::

## 再启动一次 hello 给咱们看看

笔者得承认，刚才这段串口输出还回答不了开头那个问题。您看最后那回 `cat` 读的是什么？是 `note`。咱们想改的却是 `hello`。就算有人把 `hello` 的长度改坏了，只要 `note` 里的内容没动，两回读出来的字还会相同。至于您在前面看到的 `hello from user`，那会儿咱们还没试着往 `hello` 里写东西呢。

那咱们给实验副本再加一回启动。请您在 Ubuntu 里执行下面几句，等新目录建好了再进去。要是您用过这个名字，就请换个没用过的名字。

```bash
cd ~/cppos-lab
mkdir lab/readonly && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/readonly/
cd ~/cppos-lab/lab/readonly
pwd
nano user/diagnostics/parent.cpp
```

在副本的 `Print("file round-trip ok\n");` 前面，您加上下面这一段。笔者还顺带叫了一次 `ls`，咱们看看是不是有人又给同一个名字添了一条记录。

```cpp
    if (!run_child("hello") || !run_child("ls")) {
        return 1;
    }
```

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target run
```

这一次请您只看 `write: save failed` 以后的那段。笔者在副本里看到了：

```text
write: save failed
hello from RAM
hello from user
busy cat hello ls mark mem parent ps test worker write note
file round-trip ok
all processes reaped, free pages: 256
```

您看，刚才还拿来当文件名的 `hello` 能重新启动，目录里也只出现了一回。可笔者要是问得再细一点，整个 ELF 每一个字节都还跟原来相同吗？这次咱们只能说，跑到打印这句话再正常退出所需要的内容还在。要想知道 ELF 里的每个字节有没有变过，咱们还得有一份可以逐个字节比较的原件。

## 把登记的顺序调过来

请您敲 `cd ~/cppos-lab/mine`，打开第二篇拿过来的 `test/ramfs.cpp`。您看里面的 `check_mounted_image`，咱们拿一段有 513 字节的数组当作只读映像，起了个名字叫 `sh`。您别到刚才的目录里去找这个程序，咱们只是在 Ubuntu 上试这个类，根本没把数组当作真的程序执行。

咱们拿一个字母去写 `sh`，接着又试了一次写零个字节。您看两次都得返回 `-1`，随后 `find` 交回来的地址和长度还要跟原来一致。您再往下看，测试给了 `read` 一个够大的接收数组，把读到的字节和原件交给 `std::memcmp`。咱们给它的长度是原件的 513 字节，所以中间碰到零也不会停。C++23 里这次比较返回 0 才表示指定范围内的内容一样。<RefLink :id="1" preview="std::memcmp 比较两个内存区域开头指定数量的字节。" />

您在这里还能看出一件事。咱们直接调用 `RamFs::read` 能读到 513 个字节，可 `cat` 的接收数组只有 512 字节。您要是让 `cat` 读这么大的映像，读不下可不能说明它是只读的。只读说的是咱们不能通过 `write` 改它的内容。假如登记的是一份很小的映像，您给的接收数组放得下，`read` 照样会把字节复制进去的。

那要是咱们已经有了可写文件，再给同一个名字登记程序呢？您往下找 `check_writes`，咱们给 `s` 写了一份空文件，紧接着检查的就是 `!files.mount("s", kImage)`。因为 `mount` 检查的是名字有没有登记过，所以文件里有没有内容都不影响结果。咱们专门跑一下这一组：

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target host_ramfs
ctest --test-dir build-11 -R '^host\.ramfs$' --output-on-failure
```

如果您在调换次序以后才失败，咱们就回头看 `mount` 里的 `index_of(name) != count_`。您只给 `write` 加上拒写程序的判断，管不了从另一个入口来的重名登记。

笔者还想试试另一种写法，咱们压根没碰程序名，就拿已经写好的 `note` 再写一次，可这次偏偏没写成。下一篇咱们[用同一个名字把旧内容读回来](./07-preserve.md)，看看这次失败有没有把文件改了一半。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="std::memcmp" url="https://en.cppreference.com/w/cpp/string/byte/memcmp.html" />
</ReferenceCard>

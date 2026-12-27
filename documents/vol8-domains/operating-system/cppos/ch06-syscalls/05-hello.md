---
title: "让 hello 自己打出 hello from user"
description: "用 hello 替换 probe，从用户 ELF 找到文字，核对写入、分批返回、退出和页回收。"
chapter: 6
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

# 让 hello 自己打出 hello from user

咱们[上回为了看清返回值](./04-resume.md)，把用户程序改成了写三个字节再做一次比较。假如您今天只想写个 Hello World，还得亲自数一遍字符串里的字节数，未免也太麻烦了。咱们给用户程序写的 `Print` 这就能派上用场了。

## 把第五站用来做试验的程序换下来

请您在 WSL2 的 Bash 里回到手写工程。咱们把临时做试验的 `probe` 也留一份在工程外面。上回保存的原版叫 `probe-original.cpp`，这回笔者给试验用的版本起名叫 `probe-return.cpp`。

```bash
cd ~/cppos-lab/mine
mkdir -p user/commands ~/cppos-lab/lab/ch06
mv -n user/diagnostics/probe.cpp ~/cppos-lab/lab/ch06/probe-return.cpp
```

如果您重复做过这次实验，`mv -n` 不会替换已有的备份。请您核对两份内容，想都留着的话就给新备份另起个名字。咱们下面还要改应用列表，所以即使旧文件留在了目录里，构建内核的时候也不会自动带上它。

请您新建 `user/commands/hello.cpp`，把下面的 C++23 程序写进去。咱们打个招呼用不上启动参数，不过 `Main` 还得照 `runtime.hpp` 里的声明接收它。这里笔者用 `[[maybe_unused]]` 告诉编译器这个参数是有意留着不用的。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("hello from user\n");
    return 0;
}
```

您看，写用户程序的时候连内核函数的名字都不用知道了。咱们在 `Main` 里调用的是用户运行库的 `Print`。那 `return 0` 返回给了谁呢？是 `boot/user.cpp` 里的 `UserStart`，它拿到的零正好交给 `Exit`。您可别顺手写成 `return 42`，咱们已经把正常退出的值改成了零。

请您打开 `cmake/rv64.cmake`，找到咱们给每个应用建目标的 `cppos_image`。您往下翻到 `foreach(source IN ITEMS ...)`，就能看见原来列在里面的 `probe.cpp` 了。咱们把它换掉，改完了列表里就只剩 `hello` 了：

```cmake
    foreach(source IN ITEMS
            user/commands/hello.cpp)
```

为什么笔者特地强调要换掉？您看看 `LoadUser(space, context, kPrograms[0].image, "")` 就知道了，咱们的内核还不会按名字挑选应用。要是您把 `hello` 追加到原来的 `probe` 后面，哪怕两个 ELF 都编译成功了，内核也只会装入排在前面的 `probe`。

接着咱们打开 `test/boot.cmake`，只把文件开头的 `set(expected ...)` 整段改成下面这样。第五站让内核打印 42 的代码已经不在了，请您把对应的期望也换掉。

```cmake
set(expected
    "hello from user"
    "user image released")
```

如果您想跟本地参考工程核对，咱们这次只动了下面两份构建和测试脚本。要是 `diff` 什么也没打出来，就表示您手里的文件跟参考工程里的一样。您要是看到差异，也可以对着前面的两处修改检查，自己的注释不必改成一样。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch06-syscalls"
diff -u "$ref/cmake/rv64.cmake" cmake/rv64.cmake
diff -u "$ref/test/boot.cmake" test/boot.cmake
```

## 两行字分别是谁写的

请您检查 `boot/kernel.cpp`，上回为了观察返回位置加的 `count` 和打印寄存器的代码都应该已经去掉了。咱们重新配置并运行普通内核。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-06 -G Ninja
cmake --build build-06 --target run
```

笔者这回在 OpenSBI 的启动信息下面读到了：

```text
hello from user
user image released
```

您可能觉得第二行也是 `hello` 写的。可咱们往 `Main` 里一瞧，哪儿有 `user image released` 呀？请您在 `boot/kernel.cpp` 的 `KernelMain` 里找找这句英文，顺便看看它前面的 `Require`，检查的是页池空闲的页数是不是回到了 `memory::kPageCount`。咱们这个配置一共 256 页，少还一页也到不了第二行。

那第一行就一定是用户写的吗？笔者想多查一步。因为哪怕咱们把第一行也挪到 `KernelMain` 里打印，光看终端上的两行英文您根本分辨不出来。咱们去看里面那个用户 ELF。

```bash
cd ~/cppos-lab/mine
llvm-objdump -s -j .rodata build-06/kernel-programs/hello.elf
llvm-objdump -d build-06/kernel-programs/hello.elf
```

```text
Contents of section .rodata:
 1009a 68656c6c 6f206672 6f6d2075 7365720a  hello from user.
 100aa 00                                   .
```

您从地址 `0x1009a` 数起，第一行最后的 `0a` 是换行，下一行的 `00` 才是字符串的结束标记。咱们拿结束标记的地址减去开头的地址，`0x100aa - 0x1009a` 得到的正好是 16。要是您算出 17，大概是把程序用来判断结束的零也算进了输出。

咱们在反汇编里找一个用到 `0x1009a` 的地方。这里的用户文件去掉了符号，您可以从入口调用的 `Main` 找起。笔者这里读到的几条指令如下：

```text
   10082: 00000517     auipc a0, 0x0
   10086: 01850513     addi a0, a0, 0x18
   1008a: 00000097     auipc ra, 0x0
   1008e: fa4080e7     jalr -0x5c(ra) <.text+0x2e>
   10092: 4501         li a0, 0x0
```

请您算算头两句，`0x10082 + 0x18` 就是咱们找到的字符串地址。后面两句调用 `0x1002e` 的代码，那一段里能找到逐字节读取的 `lbu`，还有把上限装进寄存器的 `li a1, 0x200`。等 `Print` 返回的时候，咱们才用 `li a0, 0x0` 准备好 `Main` 的返回值。

您要是对着上篇的地址找 `ecall`，这回可找不着了。换了程序以后，笔者这里的用户 `ecall` 在 `0x10078`，下面的 `ret` 在 `0x1007c`。咱们收到写请求以后还得让用户程序接着跑，所以在调用 `WriteConsole` 之前就给保存的 `context.pc` 加了四个字节。您算算，正好就到了 `ret`，咱们不用把 `0x10078` 写进内核。

那 `Exit` 走的也是同一条 `ecall`，怎么不再执行一回 `ret` 呢？请您回到 `run_image` 看看，咱们在 `kExit` 分支里检查完退出值就直接返回了，连下面给 `context.pc` 加四的那一行都没走到。

还有个容易误判的地方。您在外层的 `kernel.elf` 里搜 `hello from user` 也可能搜得到，因为咱们把用户文件整个嵌进去了。那怎么验证这几个字到底是谁选的？请您打开 `user/commands/hello.cpp`，咱们只把 `Main` 里传给 `Print` 的字符串改成 `"hello from mine\n"`。开头的 `user/runtime/runtime.hpp` 也有个 `user`，您可别把头文件的路径也改了。内核和测试的代码都别动，请您再跑一遍。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
```

```text
hello from mine
user image released
```

这回咱们改的是用户程序给的文字，终端上只有第一行跟着变了。要是您第一行还看见 `hello from user`，请回头看看 `hello.elf` 的 `.rodata`。如果那里面写的也是 `user`，就检查刚才编辑的是不是 `mine` 目录里的源文件。如果用户文件已经变了，您再到 `cmake/rv64.cmake` 里找生成 `images.S` 的命令。咱们得把 `${programs}` 列在 `DEPENDS` 里，这样用户程序重新链接的时候才会带着内核一起更新。<RefLink :id="1" preview="列入 DEPENDS 的可执行目标更新时会重新生成输出" />

## 513 个字节到底打不打得出来

请您回到 `Main`，只把 `Print` 里的问候改回 `"hello from user\n"`，再把改好的短程序备份到工程外面。下面咱们要在同一个文件里试一段稍长的代码，试完还得从备份里找回原来的 `hello`。

```bash
cd ~/cppos-lab/mine
cp user/commands/hello.cpp ~/cppos-lab/lab/ch06/hello-short.cpp
```

请您把 `user/commands/hello.cpp` 全文临时换成下面这段。给 `WriteAddress` 的几组数，咱们在本机上检查过其中的一些，这回让真正运行在 U 态的程序把它们交给内核。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    if (WriteAddress(0x7fffff, 2) != -1 || WriteAddress(0x80200000, 1) != -1 ||
        WriteAddress(0, 1) != -1 || WriteAddress(0, 0) != 0) {
        return 1;
    }
    char line[514];
    for (size_t i = 0; i < 512; ++i) {
        line[i] = 'x';
    }
    line[512] = '\n';
    line[513] = '\0';
    if (Write(line, 513) != -1) {
        return 2;
    }
    Print(line);
    Print("hello from user\n");
    return 0;
}
```

咱们头一个请求从栈顶最后一个字节起读，读两个就越过了上界。第二个请求给的是内核代码的地址，第三个指向根本没映射的第零页。您如果在用户程序里直接读这些地址，有可能连发请求的机会都没有。现在咱们递过去的是整数，内核检查完就能把 -1 交回来了。

您再把最后两次 `WriteAddress` 放到一起看。给的地址都是零，怎么只把长度从 1 改成 0 就能成功？按咱们写的 `Space::check`，地址零在上界以下又不用访问任何页，所以这回应该返回零。

请您再看数组，咱们在栈上确实准备了 514 个字节。前 512 个位置里放的都是 `x`，剩下的两个位置留给换行和结束标记。`Write(line, 513)` 给的长度完全没有超过数组大小，它失败只能说明另外的限制起了作用。咱们接着把**同一个数组**交给 `Print`，这回连换行也该写出来了吧？

为了不用对着满屏的 `x` 数数，请您在 `boot/kernel.cpp` 里的 `context.pc += rv64::kEcallBytes;` 正上方临时加上下面三行。咱们已经处理完退出分支了，所以这里能看到其余请求的第二个参数。

```cpp
        Print("size=");
        Decimal(args.second);
        Print("\n");
```

咱们用 `tee` 的时候，连 OpenSBI 的开机消息也一起存了下来。还记得咱们在第四站遇到的零字节吗？笔者用 OpenSBI 1.3 跑的时候，少了 `-a` 就只能看到二进制文件匹配的提示了，所以这里还得请 `grep` 按文本来读。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run | tee ~/cppos-lab/lab/ch06/sizes.log
grep -aoE 'size=[0-9]+' ~/cppos-lab/lab/ch06/sizes.log
```

```text
size=2
size=1
size=1
size=0
size=513
size=512
size=1
size=16
```

您看，前四次都回到了用户程序，才有第五次直接写 513 字节的尝试。它也按要求返回了 -1，否则咱们就会从 `Main` 返回 2，后面的 512 和 1 根本不会出现。最后那个 16 就是短字符串的长度。咱们这回还顺带验证了从用户栈和从只读数据里都能取出文字。

笔者特地没给 `grep` 的表达式加行首标记。因为那 512 个 `x` 的末尾还没换行，您在原始输出里看到的 `size=1` 正好接在最后一个 `x` 后面。等内核打完了诊断信息，用户单独请求的那个换行才送到串口，所以紧接着还多了个空行。

如果您只看到了 `panic: user exit`，请在退出分支的 `Require` 上方临时加上 `Decimal(args.first);` 和 `Print("\n");`。退出值是 1 的话，咱们就按请求顺序找哪一次地址检查没得到预期值。要是读到了 2，请您检查 `Write` 有没有擅自分批，以及 `WriteConsole` 的大小判断。查完请您去掉这两句。

## 屏幕没显示的字节，到底写出去了没有

请您把打印 `size` 的三行去掉。第三篇咱们自己写了个本机的 `Put`，看到了 `WriteConsole` 遇到零也会继续调用 `Put`。可那毕竟是咱们自己写的替代函数，接下来交给 OpenSBI 还能不能看到相同的结果？

咱们继续借用 `user/commands/hello.cpp`，请您把全文改成下面这样。要是想留下刚才用长数组的版本，您可以另存到 `~/cppos-lab/lab/ch06/long.cpp`。可别把 `hello-short.cpp` 覆盖了，咱们还得用它恢复短程序。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    const char text[] = {'A', '\0', 'B', '\n'};
    Print(text);
    return Write(text, sizeof(text)) == 4 ? 0 : 1;
}
```

这次笔者故意让 `Print` 和 `Write` 用上了同一个数组。因为紧跟在 `A` 后面的就是零，咱们给 `Print` 的字符串到这里就结束了，连后面的换行都没带上。后面的 `Write` 却拿到了整个数组的长度。它要是也只写了一个字节就返回 1，咱们的程序就会以 1 退出。

您可以直接用 `run` 看，不过光看终端显示的字母，少打了一个零也发现不了。咱们让 Bash 把这次运行的输出写到另一个文件里，再用 `od` 看每个字节的十六进制值。这里 `-An` 省掉左边的地址，`-tx1` 让咱们按一个字节一组来看，`-v` 则让内容相同的行也照常显示。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run > ~/cppos-lab/lab/ch06/bytes.log
tail -c 96 ~/cppos-lab/lab/ch06/bytes.log | od -An -tx1 -v
```

请您在末尾找连续的 `41 41 00 42`。笔者这里的第一个 `41` 属于 `Print`，后面的 `41 00 42` 才属于 `Write`。您再找后面的 `0a`，就能认出用户程序给的换行了。要是您的输出在换行附近多了回车 `0d`，请把它跟中间的 `00` 分开看，咱们要找的零夹在第二个 `A` 和 `B` 之间。

这里还有个小地方，咱们没有给 `text` 的最后再补一个零，为什么 `Print` 却能用？因为在它读取到下标 1 的时候就已经找到了零，用不着碰后面的 `B`。假如您把下标 1 改成一个普通的空格，数组里面就找不到字符串的结尾了。您真想这么试，得给数组末尾的 `\0` 再腾个位置。现在数组有五个字节了，咱们传给 `Write` 的长度也要改成 `sizeof(text) - 1`，这样写出去的才是头四个字节。

## 测试脚本怎么知道程序跑完了

现在咱们故意留着刚才的四字节版本，运行一次下面的命令。咱们只编译普通内核，再让 CTest 单独跑它的启动测试。您应该能看到一项失败，因为程序虽然正常退出了，咱们却没让它打出测试里约好的 `hello from user`。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target kernel
ctest --test-dir build-06 -R '^rv64\.kernel$' --output-on-failure
```

请您回到 `test/boot.cmake`，在 `foreach(event IN LISTS expected)` 里看看脚本是怎么找文字的。咱们找到了第一段，就算出它结束的位置，把余下的内容留给下一轮去找第二段。所以即使您把两句英文都打出来了，可要是唯一的回收消息跑到了用户的问候前面，脚本在问候后面就找不到它了，测试照样过不了。

为什么还要检查输出里有没有 `panic:`？您回想咱们上回去掉引用的试验，内核明明报了错，可它照样调用了 `Shutdown`，QEMU 也就跟着退出了。咱们如果只看虚拟机的进程结束没有，恰好会把内核自己报告的错误漏掉。脚本还给运行时间和日志大小留了上限，所以您如果又遇到了反复执行 `ecall` 的情形，也别把它当成普通的文字不匹配。

请您留意 `cmake --build` 和 `ctest` 是两句命令。改了源码只跑后面一句，CTest 启动的仍然是磁盘上已有的内核。刚才咱们故意把构建步骤写出来，平时用的 `check` 则已经把两个内核和本机测试列作了依赖。所以下回您改了用户程序还想连带检查整个工程，用 `check` 就方便多了。

## 把小程序留给下一站

::: warning 通过启动测试也可能留下了试验代码
咱们的 `test/boot.cmake` 按顺序寻找两段文字，却没有限制串口里出现的其他内容。笔者用长数组的版本去跑 `check`，五项也都通过了。请您确认已经去掉了内核里打印 `size` 的三行，咱们再恢复短程序。
:::

```bash
cd ~/cppos-lab/mine
cp ~/cppos-lab/lab/ch06/hello-short.cpp user/commands/hello.cpp
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
cmake --build build-06 --target check
```

请您核对 `run` 的末尾只剩 `hello from user` 和 `user image released`。`check` 还会跑页池、地址空间和 ELF 的本机测试，再分别启动普通内核和带未定义行为检查的内核。笔者恢复以后用 CTest 4.5.2 跑出来的结果是：

```text
100% tests passed out of 5
```

如果您用的是 Ubuntu 的 CMake 3.28.3，读到的会是 `100% tests passed, 0 tests failed out of 5`。两边跑的都是五项测试。

您再看一眼 `run_image` 里的循环。咱们从 `RunUser` 回来，得看 `kTrap.cause` 才知道用户程序是不是执行了 `ecall`。要是取指时缺了页，咱们的内核就报 `panic: unexpected trap` 并关机了。只有确认是用户态的 `ecall`，而且用户程序没请求退出，咱们才拿同一个 `Context` 再调一次 `RunUser`。您看刚才的 `hello`，它发出写请求以后就是这么回到 `ecall` 后面那句 `ret` 的。

那咱们把同一个 `worker` 程序运行两回，能不能把头一回的 `Context` 留着，让第二回的 `worker` 也打几个字？到了[让多个进程轮流运行的第七站](../ch07-processes/index.md)，您就能看见两个进程各自从上回停下来的地方接着跑了。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Kitware" title="CMake: add_custom_command, DEPENDS" url="https://cmake.org/cmake/help/latest/command/add_custom_command.html" />
</ReferenceCard>

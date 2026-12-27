---
title: "用 Spawn 启动一个子进程"
description: "从 Bash 的后台进程回到 cppos，写出 parent 和 Spawn，把程序名与参数从用户地址空间送进内核。"
chapter: 8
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

# 用 Spawn 启动一个子进程

咱们学写[第一个 C++ 程序](../../../../vol1-fundamentals/ch00/03-first-program.md)的时候，在 `main` 的末尾写了个 `return 0`。当时要是您问笔者，怎么知道程序确实返回了零？笔者大概会请您在 Ubuntu 的终端里再敲一句 `echo $?`。

可咱们现在写到操作系统了，总该追问一句吧。刚才那个程序都已经退出了，连它用的栈都还给了页池，咱们问谁要这个数去？

## 在 Ubuntu 里试一回

请您在 WSL2 里打开 Ubuntu 的 Bash 终端，下面的命令可以整段粘进去。如果您平时用的是别的命令行解释器，敲一次 `bash` 就能切过来了。咱们暂时不编译 C++，就让 Bash 自己启动一个返回 `37` 的小程序。

```bash
(exit 37) &
child=$!
printf 'pid = %s\n' "$child"
wait "$child"
printf 'status = %s\n' "$?"
printf 'now = %s\n' "$?"
```

笔者这次挑出 `printf` 打印的几行，结果是这样的：

```text
pid = 733728
status = 37
now = 0
```

您那里的第一个数字多半不同，终端还可能多报两行后台任务的消息。咱们在括号里面执行了 `exit 37`，退出的是 Bash 另外启动的子进程。因为末尾写了 `&`，原来的 Bash 不必等它结束就可以执行下一条命令了。要是您在交互终端单独敲了 `exit 37` 回车，退出的可就是您眼前的 Bash 了。

咱们紧接着用 `$!` 取出刚刚放到后台的进程编号，存进了变量 `child`。等敲到 `wait` 的时候，咱们才拿着编号去问这个进程最后是怎么退出的。您看，启动程序拿到了一个数，等程序退出又拿到了一个数。要是咱们启动了两份一模一样的程序，光报个名字怎么知道要等哪一份？刚才存下来的编号就派上用场了。

那最后的 `0` 又是从哪里来的？您倒回去看，负责打印 `status` 的 `printf` 也顺利执行完了。咱们再取 `$?`，拿到的就是 `printf` 的结果。要把退出码留给后面的代码用，咱们得趁下一条命令还没改动它就用 `status=$?` 存下来。<RefLink :id="3" preview="Bash 手册里问号和叹号各有各的含义。" />

> 笔者在 Bash 里还多试了一回，拿同一个后台任务的编号连着等了两次。每回 `wait` 一结束就打印它的退出码，结果居然两回都是 `37`。咱们这里用的是 Bash 内置的命令，不能凭它推断内核给同一个进程保留了几份退出记录。到了本站末尾，咱们会直接测自己写的系统调用。

## 同一个可执行文件能有两个返回值吗？

咱们写个 C++23 程序试试。这回请您在 Ubuntu 的终端里新建一个实验目录，和咱们平时写内核的 `mine` 分开放。如果目录名已经用过了，您可以给下面的 `status` 目录换个名字。

```bash
mkdir -p ~/cppos-lab/lab
mkdir ~/cppos-lab/lab/status
cd ~/cppos-lab/lab/status
nano status.cpp
```

笔者只想知道启动的时候有没有额外带一个参数，至于参数里面写了什么，咱们这次用不上。所以 `main` 的第二个参数只写类型就够了。

```cpp
int main(int argc, char**) {
    return argc == 1 ? 37 : 38;
}
```

咱们在终端里敲 `./status`，光是程序名就占了一个参数的位置，所以 `argc` 是 `1`。您再多打一个空格和 `extra`，这回 `argc` 就变成了 `2`。咱们把两个进程都放到后台去，取退出码的时候故意把次序倒过来。

```bash
cd ~/cppos-lab/lab/status
export PATH="/usr/lib/llvm-20/bin:$PATH"
clang++ -std=c++23 status.cpp -o status
./status &
a=$!
./status extra &
b=$!
wait "$b"
second=$?
wait "$a"
first=$?
printf 'second = %s, first = %s\n' "$second" "$first"
```

```text
second = 38, first = 37
```

您看，咱们从头到尾只编译了一次，磁盘上也就一个叫 `status` 的可执行文件。假如咱们在这个文件里留个位置放退出码，后退出的进程一写，前一次的结果可就没了。可现在咱们拿着 `b` 问到了 `38`，回过头来用 `a` 还能问到原来的 `37`。您在上一站给两份 `worker` 分别存寄存器的时候，其实已经在做很相似的事情了。

要是您把 `a=$!` 挪到第二次启动之后，`a` 和 `b` 取到的就都是最近一次放到后台的进程编号。要是结果跟笔者的不一样，咱们不妨把两个编号打印出来比一比。请您找到 `wait "$b"`，在它的上一行加上：

```bash
printf 'a=%s b=%s\n' "$a" "$b"
```

要是 Bash 提示等的进程不属于它，也请您看看中途有没有换过终端。您重新开了个窗口，哪怕重新填了一模一样的数字，发出等待请求的 Bash 也已经换了。

咱们还得留意一下，输出里的 `second` 排在前面，是因为咱们特地把它写在了 `printf` 的格式串开头。就连两条 `wait` 的顺序也只能说明咱们按这个次序取值。至于哪个进程更早跑完的，笔者可看不出来。等到了自己写的内核里，咱们就能在退出的地方也加一句打印，亲眼看看两边的次序了。

## 让用户程序自己挑要启动的程序

请您回到上一站的工程，打开咱们写调度循环的文件：

```bash
cd ~/cppos-lab/mine
nano kernel/core/dispatch.cpp
```

您翻到 `Kernel::run` 的定义。上一站咱们把 `"A"` 和 `"B"` 都写在了这里。现在您哪怕只想跑一遍 `hello`，也得回来改内核的代码。笔者想把选什么程序、给什么参数这两件事交给一段普通的用户代码。

咱们把发起请求的进程叫作父进程，把内核应它的请求创建的进程叫作子进程。比如稍后咱们要写的 `parent` 是 `worker` 的父进程，哪天您让 `worker` 也请求启动一份 `hello`，那它又成了 `hello` 的父进程。您可别根据文件名去认谁是谁的父进程。

咱们给这个请求起名叫 `Spawn`。如果您以后在 Linux 的程序里见到 `posix_spawn`，也能看到由调用者指定程序映像、创建子进程的做法。不过 POSIX 的接口要通过指针带回进程编号，您还可以传进去一组参数和环境变量。咱们只有内核里现成的程序表，查找映像靠的是名字，传给 `Main` 的也只是一串字符。笔者干脆让 `Spawn` 直接返回新编号。<RefLink :id="1" preview="对照 posix_spawn 的 pid 参数、可执行文件路径和返回值。" />

要是您刚换了一台电脑，请按[第一站的安装说明](../ch01-boot/01-first-boot.md)更新 Ubuntu 24.04 的软件包索引，把咱们要用的 `clang-20`、`lld-20`、`llvm-20` 和 `libclang-rt-20-dev` 等工具装好。咱们沿用[第二站的裸机头文件](../ch02-frames/01-headers.md)，确认上一站的程序还能跑。

您用 `Ctrl+X` 退出编辑器，咱们换到新的 `build-08` 目录构建。要是上回手动指定了 OpenSBI，您得在下面 `cmake -S` 那行末尾加上 `-DCPPOS_SBI=`，等号后面仍然填固件文件的绝对路径。原来用 `default` 的话就不用改了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-08 -G Ninja -DBUILD_TESTING=ON
cmake --build build-08 --target check
```

您该能看到 `host.process` 和两项 `rv64` 测试都通过。要是 CMake 报了 `Check CPPOS_RV64_CXX_HEADERS`，咱们就查查导出的目录里能不能找到 `memory`：

```bash
ls "$CPPOS_RV64_CXX_HEADERS/memory"
```

因为 CMake 第一次配置时就把目录写到了缓存里，所以您改好环境变量以后，还得把新的路径交给 CMake。咱们重新配置再跑测试：

```bash
cmake -S . -B build-08 -G Ninja -DBUILD_TESTING=ON \
  -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-08 --target check
```

## 把 parent 编译出来

咱们给这次调用挑个编号。请您打开内核和用户程序共用的头文件：

```bash
nano kernel/abi/syscall.hpp
```

您找到 `Call` 的定义，把下面的枚举项插到 `kYield` 和 `kInvalid` 之间，末尾的逗号别漏了。

```cpp
    kSpawn = 4,
```

接着咱们打开 `user/runtime/runtime.hpp`。请您在 `GetPid` 的声明后面加上：

```cpp
long Spawn(const char* name, const char* args = "");
```

笔者有意把第二个参数的默认值写成了空字符串。咱们要给 `worker` 传名字的时候就写 `Spawn("worker", "child")`。换成用不上参数的 `hello`，您写 `Spawn("hello")` 就够了。虽然字符串里没有要打印的字，内核还是能从它指向的地方读到一个表示结束的零字节。要是咱们传了个空指针，内核连表示结束的零都读不到。

您打开 `user/runtime/runtime.cpp`，在 `GetPid` 的函数体后面写下定义。这里就不用再写一遍默认值了。

```cpp
long Spawn(const char* name, const char* args) {
    return rv64::Invoke(Call::kSpawn, reinterpret_cast<uintptr_t>(name),
                        reinterpret_cast<uintptr_t>(args));
}
```

您不妨把上面这段和原来的 `Write` 并排看看。`Write` 给了内核一个地址和一段长度，咱们这回给了两个地址。`reinterpret_cast` 在这里把指针转换成能放进整数寄存器的值。可咱们还没复制过哪怕一个字节，字符串里的字符全在父进程那边。

咱们顺着 `rv64::Invoke` 再走几步。到了 `EnvironmentCall` 的入口，`a0` 和 `a1` 分别带来了两个地址，而系统调用号还在第四个参数寄存器 `a3` 里。您翻一下 `kernel/device/rv64/cpu.S`，里面那句 `mv a7, a3` 这回搬过去的数就是 `4`。咱们一直到执行 `ecall` 才从用户态陷入内核。<RefLink :id="2" preview="ECALL 在用户态执行时产生环境调用异常。" />

现在请您新建 `user/diagnostics/parent.cpp`，咱们拿 `hello` 试试。笔者还想趁机查一查，咱们传进去一个不存在的名字会怎么样。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    if (Spawn("missing") != -1) {
        return 1;
    }
    const long kHello = Spawn("hello");
    if (kHello <= 0) {
        return 1;
    }
    Print("parent: spawned\n");
    if (Yield() != 0) {
        return 1;
    }
    Print("parent: resumed\n");
    return 0;
}
```

您看，咱们还没写等待的功能，怎么让 `hello` 跑起来呀？上一站咱们已经写过 `Yield` 了。只要 `parent` 调用它让出了处理器，排在后面的 `hello` 就有机会运行。可等到 `parent` 再次运行的时候，咱们就能认定子进程已经结束了吗？

请您打开 `cmake/rv64.cmake`，找找上回咱们在 `foreach` 里列出的两个用户程序。咱们把新写的 `parent` 插在中间，原来的右括号还跟着 `worker.cpp`：

```cmake
foreach(source IN ITEMS
        user/commands/hello.cpp
        user/diagnostics/parent.cpp
        user/diagnostics/worker.cpp)
```

咱们在终端里只编这个新程序：

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target kernel_app_parent
ls build-08/kernel-programs/parent.elf
llvm-objdump -d build-08/kernel-programs/parent.elf | grep -A1 ecall
```

您能在 `ecall` 后面看到 `ret`。咱们的用户程序已经能发出请求了，内核认得这个 `4` 吗？链接用户程序的时候可没人替咱们查。

要是您连 `kernel_app_parent` 都找不到，请检查一下 `foreach` 里面添的那行，改好了再跑一遍 `cmake -S . -B build-08`。要是报找不到 `Spawn` 的定义，您就回去对照两个参数的类型 `const char*`，看看声明和定义有没有写成两个不同的函数。

## 内核能直接拿着地址查程序表吗？

请您回想一下咱们让两个进程用同一个虚拟地址的实验。换了一棵页表，同一个数就能指向不同的物理页。咱们要读的 `"hello"` 在 `parent` 的地址空间里。可要是把刚拿到的数直接转回指针送进 `find_image`，那里面的 `*right` 用的可就是内核此刻的地址翻译方式了。

咱们以前给 `Space` 写过一个 `string`，传进去父进程的虚拟地址，它就沿着父进程的页表把字节读到内核提供的数组里。请您打开 `kernel/core/dispatch.hpp`，在 `Kernel` 类的 `private:` 下找到 `system_call`，把下面的声明放在它前面：

```cpp
    [[nodiscard]] long spawn(const Process& caller);
```

咱们再回到 `kernel/core/dispatch.cpp`。请您找到 `find_image` 所在的匿名命名空间，在这个命名空间的右大括号后面写下函数定义。原来的 `Kernel::system_call` 就跟在它后面：

```cpp
long Kernel::spawn(const Process& caller) {
    char        name[process::kNameSize];
    char        arguments[process::kArgumentSize];
    const auto& args = caller.context.args;
    if (!caller.space.string(name, args.first, sizeof(name)) ||
        !caller.space.string(arguments, args.second, sizeof(arguments))) {
        return -1;
    }
    return tasks_.spawn(caller.pid, find_image(name), name, arguments);
}
```

笔者想请您特别看一下 `sizeof(name)`。咱们只给名字留了 16 个字节。要是这 16 个位置全放满了字母，`Space::string` 读到哪里去找结尾的零呀？它用完了数组就会返回 `false`，所以哪怕第 17 个字节刚好是零，咱们也得拒绝这个请求。放参数的数组有 128 个字节，咱们也得给结尾留一个位置。

还有一种失败的情形。您看 `Space::string` 里每次只读一个字节，哪怕前面的字节都读得好好的，跨页以后只要有一个字节读不到了，咱们就得让这次 `Spawn` 返回 `-1`。

::: warning
咱们现在还不能构建整个内核。您数一下最后一行的实参，上一站的 `Processes::spawn` 只收三个，这回笔者在最前面加了 `caller.pid`。而且 `switch` 还没处理新添的枚举值。如果您习惯在每次保存后自动构建，可以把目标改成刚才的 `kernel_app_parent`。
:::

等到字符串都读好了，咱们才让 `find_image(name)` 去找程序。那开头故意传进去的 `"missing"` 呢？您顺着程序表找到末尾，`find_image` 会返回一个空的 `Image`。接下来咱们还得看看，装载失败的这一次，会不会把留给 `hello` 的进程编号也用掉。咱们去[给进程表加上父进程一栏](./02-parent.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="The Open Group" title="POSIX.1-2024: posix_spawn, posix_spawnp" url="https://pubs.opengroup.org/onlinepubs/9799919799/functions/posix_spawn.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
<ReferenceItem :id="3" author="GNU Bash" title="Special Parameters" url="https://www.gnu.org/software/bash/manual/html_node/Special-Parameters.html" />
</ReferenceCard>

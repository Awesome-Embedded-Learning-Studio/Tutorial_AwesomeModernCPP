---
title: "在进程表里记下谁启动了谁"
description: "给 Process 添上父进程编号，沿着创建过程找到编号分配的时机，再让 parent 先后试着启动 missing 和 hello。"
chapter: 8
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 在进程表里记下谁启动了谁

咱们[刚写的 Spawn](./01-spawn.md) 里面有一件挺有意思的事。用户程序只给了两个参数，可到了 `tasks_.spawn`，除了查出来的映像，笔者还往里面添了一个 `caller.pid`。既然 `parent` 调个 `GetPid()` 就知道自己的编号，为什么不干脆让它把编号一起传进来呢？

您试着替另一个进程想想。假如 `parent` 才是编号为 `1` 的进程，可编号为 `2` 的程序也填了个 `1` 来创建子进程，等这个子进程退出了，咱们该把结果给谁？内核在处理 `ecall` 的时候，明明已经知道刚才运行的是哪一个进程，咱们何必再让用户程序填一遍，还得回来核对一遍呀。

## 第一个进程又是谁启动的？

咱们从开机的地方往回找。`KernelMain` 调 `Kernel::run` 的时候，进程表里还没有一个正在运行的用户进程。笔者想沿用原来的习惯，把第一个编号 `1` 留给开机时要运行的程序。这样咱们正好能拿没用到的 `0` 表示没有父进程。

请您在 WSL 的 Ubuntu 终端里回到工程目录，打开上回规定进程表大小的头文件。要是您用 `nano`，每改好一个文件就按 `Ctrl+O` 和回车保存您的改动，再按 `Ctrl+X` 就能退出了。

```bash
cd ~/cppos-lab/mine
nano kernel/process/process_config.h
```

咱们在 `namespace process` 里找到 `kInitPid`，紧挨着它的上面加一行：

```cpp
inline constexpr long kNoParent = 0;
```

您保存退出以后，咱们再打开定义进程的头文件：

```bash
nano kernel/process/process.hpp
```

请您找到 `struct Process`，在原来存放 `pid` 的地方加上父进程的编号。这里笔者把原来的一行也列出来了，您只添第二行就好：

```cpp
long pid = 0;
long parent = 0;
```

`pid` 记的是这个进程自己的编号，咱们现在让 `parent` 记创建它的进程编号。比如眼前的 `hello` 创建成功以后，咱们就应该能在它的表项里同时读到 `pid == 2` 和 `parent == 1`。等到要收退出码了，咱们也就能像 `waitpid` 等指定编号的子进程那样，查出请求等待的是不是它的直接父进程。<RefLink :id="1" preview="对照 waitpid 的直接子进程限制。" />

咱们说的表项，就是 `slots_` 这个数组里的一个 `Process` 对象。要是您正打算把 `parent` 写成 `Process*`，笔者倒想请您把上一站的 `finish` 再看一眼。进程退出的时候，咱们把 `state` 改成 `kFree` 就走了，那个对象的地址可一点儿都没变。下回咱们再找个空位，完全可能把新进程放到同一个地址上去。

咱们假定编号为 `1` 的进程已经退出了，后来编号为 `3` 的进程又用到了原来的位置。如果当初咱们只留下了一个指针，您现在顺着它去读 `pid`，读到的就是 `3`。可当初启动 `hello` 的明明是 `1`。所以咱们把当时的编号记下来，要用的时候再去问进程表，编号为 `1` 的进程还在吗？

> 您在别的内核里也会看到用指针表示亲属关系的写法。那得再看那里怎么保证对象还属于原来的进程。咱们这里只有八个位置，挨个找过去就可以了。至于用过的编号，咱们暂时也不打算再分给别的进程。

## 同一个编号，要去哪里找？

请您继续在 `process.hpp` 里改 `Processes` 类，把 `public:` 里面原来的 `spawn` 声明换成下面这一行，旁边的 `next` 和 `finish` 暂时保留原样。

```cpp
    [[nodiscard]] long spawn(long parent, Image image, const char* name, const char* args);
```

咱们再在 `private:` 下面、`slots_` 前面加一句声明。笔者把查找放在进程表里面，以后再写等待和退出的时候，咱们都用得上它。

```cpp
    [[nodiscard]] Process* find(long pid);
```

您打开 `kernel/process/process.cpp`，在包含 `load.hpp` 的下一行补上：

```cpp
#include "kernel/process/process_config.h"
```

咱们把 `find` 写在 `Processes::spawn` 的定义前面，别写到文件开头的匿名命名空间里去了。

```cpp
Process* Processes::find(long pid) {
    for (auto& slot : slots_) {
        if (slot.state != State::kFree && slot.pid == pid) {
            return &slot;
        }
    }
    return nullptr;
}
```

要是您只写了 `slot.pid == pid`，待会儿跑 `hello` 还真不一定能看出什么问题。咱们不妨拿上一站刚退出的 `worker` 试着手算一遍。它退出前的 `slot.pid` 是 `2`，退出以后呢？`space.reset()` 收回了页，`slot.state = State::kFree` 把位置空了出来，您找不到一句给 `slot.pid` 重新赋值的代码。所以这时您去读它还是 `2`。

咱们再拿 `2` 来找，当然不能把已经作废的记录交出去。可要是换成刚刚创建好、还没轮到运行的 `hello`，咱们也得能找到它。所以这里排除的是空位，您要是只挑 `kRunning` 就漏掉了还在等着运行的 `hello`。后面您还会遇到更奇怪的情况，进程已经不运行了，可咱们还得找得到它。

## 没有装好的进程，占不占编号？

咱们回到文件开头的 `ProcessBuilder`，把原来只带一个 `pid` 的构造函数换掉。请您核对一下，刚才在 `Process` 中写的 `parent` 应该跟在 `pid` 后面，咱们也按成员声明的顺序初始化。

```cpp
    ProcessBuilder(long pid, long parent) : pending_{.pid = pid, .parent = parent} {}
```

笔者为什么把父进程的编号写到了 `pending_` 里？您看原来给新进程起名字、装映像的代码，咱们一直改的都是 `pending_`。等这些工作都做完了，`publish` 才把准备好的对象移到表里去，父进程的编号自然也跟着过去了。您要是在 `publish` 之前直接给表里的 `slot.parent` 赋值，等到 `slot = std::move(pending_)` 这一句执行完了，刚写进去的值就又让 `pending_` 里的值给换掉了。

接下来咱们把同一个文件里的 `Processes::spawn` 整个换成下面的定义：

```cpp
long Processes::spawn(long parent, Image image, const char* name, const char* args) {
    const auto* owner = find(parent);
    if ((parent != process::kNoParent && (!owner || owner->state != State::kRunning)) ||
        next_pid_ == std::numeric_limits<long>::max()) {
        return -1;
    }
    for (auto& slot : slots_) {
        if (slot.state == State::kFree) {
            const bool kPublished =
                ProcessBuilder{next_pid_, parent}.named(name).load(image, args).publish(slot);
            return kPublished ? next_pid_++ : -1;
        }
    }
    return -1;
}
```

开头的 `if` 有点长，咱们把手上的数代进去就好读了。开机的时候传的是 `0`，`find(0)` 当然找不到进程。可咱们既然特意允许内核创建第一个进程，`parent != process::kNoParent` 就不成立了，后面检查 `owner` 的条件也就用不着看了。

等到 `parent` 自己调用了 `Spawn`，咱们传进去的 `1` 可得在表里找到，而且得是正在运行的那个进程。您试着把 `!owner` 和后面取 `owner->state` 的位置对调一下，光在纸上走就行了。要是传错了编号，`find` 返回了空指针，咱们还没来得及判断它是不是空，就已经要顺着它去读进程的状态了。

您再看末尾检查的 `max()`。咱们成功的时候还要把编号往后加一，所以到了 `long` 的最大值就拒绝创建。进程表里只有八个位置怎么还怕编号用完？因为进程退出后空出来的位置可以反复用，咱们分出去的编号可远远不止八个。

现在轮到 `Spawn("missing")` 了。咱们找到了空位，`"missing"` 也没超过名字的长度限制，轮到 `LoadUser` 才发现映像是空的，`load` 让这个构造过程进入了 `kRejected`。您顺着后面的 `publish` 看，它要求前一步已经到了 `kLoaded`，所以这次返回 `false`。

您把 `kPublished` 的值代进 `return` 那一句，这回取的是冒号右边的 `-1`，左边的 `next_pid_++` 根本没执行。这样一来咱们再创建 `hello` 拿到的仍然是 `2`，取走以后才把下一次可用的编号改成 `3`。

## 开机时只创建 parent

请您回到 `kernel/core/dispatch.cpp`。咱们把 `Kernel::run` 整个换掉，再把上一回加好的 `Kernel::spawn` 接到系统调用上。主循环下面的两处检查笔者都留着了。要是程序跑完了还有东西没收回来，咱们得分清是进程表里的位置还没空出来，还是页池里的页没还完。

```cpp
void Kernel::run(const char* initial) {
    Require(tasks_.spawn(process::kNoParent, find_image(initial), initial, "") == process::kInitPid,
            "initial process");
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
    for (const auto& slot : tasks_.entries()) {
        Require(slot.state == State::kFree, "unreaped process");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked frames");
    Print("all processes reaped, free pages: ");
    Decimal(Pages::self().available());
    Print("\n");
}
```

咱们再往上翻到 `Kernel::system_call`。请您找到 `kInvalid` 分支，把处理 `Spawn` 的代码插在它前面。这里用的 `args.first`，正是 `parent` 刚才传进程序名地址的那个 `a0` 在内存里的副本。

```cpp
    case Call::kSpawn:
        args.first = spawn(caller);
        return;
```

您要是担心把地址覆盖了，咱们回想一下右边的 `spawn(caller)` 做了什么。它读完了两串字符，给新进程装好了映像，才把新进程的编号交回来。这时用户程序也在等 `a0` 里的返回值，原来的地址就用不着留在这个寄存器里了。

最后请您打开 `boot/kernel.cpp`，找到 `KernelMain` 里启动 `worker` 的那一句。咱们只换掉启动的程序，后面的 `Shutdown()` 留着：

```cpp
Kernel{}.run("parent");
```

咱们在 Ubuntu 终端里启动改好的内核：

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target run
```

```text
parent: spawned
hello from user
parent: resumed
all processes reaped, free pages: 256
```

咱们来查一下刚才算的 `2`。请您回到 `parent.cpp`，找到创建 `hello` 以后判断编号是否为正数的地方。咱们暂时把整个 `if` 换成下面这几行，再跑一回刚才的 `run`：

```cpp
if (kHello != 2) {
    return 1;
}
```

如果您还能看到刚才的输出，就说明没能启动的 `missing` 并没占用 `2`。您也可以把条件里的 `2` 换成 `3` 再跑一回。这回返回 `1` 的明明是 `parent`，内核报的却还是 `worker failed`。咱们还留着上一站的退出检查呀，下一篇就要改它了。试完请您把判断改回原来的样子：

```cpp
if (kHello <= 0) {
    return 1;
}
```

::: warning
眼下请您只构建 `run`。上一站的 `test/process.cpp` 还在用三个参数创建进程，而 `test/boot.cmake` 还在找 `A: running`。等退出接口也改好了，咱们再一起更新测试。要是您运行 `run` 就看到 `initial process` 的报错，请核对开机传进去的名字，再查查生成的映像表里有没有 `parent`：

```bash
grep name_parent build-08/kernel-programs/images.S
```

:::

## 换一串写在栈上的参数

咱们已经知道 `Spawn` 会把用户给的两个地址交给内核，可到了 `Kernel::spawn`，装名字和参数的两个数组也都是局部变量。等到 `hello` 真能开始运行的时候，`Kernel::spawn` 早就返回了。您有没有担心过，子进程拿到的字符串会不会还在这个局部数组里呀？

笔者想拿 `worker` 做个实验，因为它会把收到的字符串打印出来。您打开父程序的源文件：

```bash
nano user/diagnostics/parent.cpp
```

咱们只把 `Main` 暂时换成下面的函数，头文件的包含保留着。您不用改 `worker.cpp`，这回咱们仍让它像上一站那样返回零。

```cpp
int Main([[maybe_unused]] const char* args) {
    char label[] = "old";
    const long child = Spawn("worker", label);
    if (child <= 0) {
        return 1;
    }
    label[0] = 'n';
    label[1] = 'e';
    label[2] = 'w';
    Print(label);
    Print(": parent\n");
    return Yield() == 0 ? 0 : 1;
}
```

咱们改完 `label` 的时候还没轮到子进程运行。等它有机会打印自己的参数了，您猜看到的是 `old` 还是 `new`？

```bash
cmake --build build-08 --target run
```

```text
new: parent
old: running
old: resumed
all processes reaped, free pages: 256
```

咱们在 `Spawn` 返回之前就把映像和栈都装好了。您顺着 `ProcessBuilder::load` 里的 `LoadUser` 找到装载器的实现：

```bash
nano kernel/process/load.cpp
```

请您翻到 `map_stack` 的末尾，看看咱们把字符串写到了哪里：

```cpp
context.sp         = memory::kUserTop - process::kArgumentSize;
context.args.first = context.sp;
return space.write(context.sp, args, length + 1);
```

咱们传进去的 `args` 在内核的局部数组里，写进去的目的地却是子进程自己的栈。末尾加的一还让咱们把字符串结尾的零一起带了过去。

咱们再往上看一行，刚才算出来的栈地址还给了谁？上回讲 `a0` 的时候，笔者说里面装着用户程序给出的地址，可别忘了那是父进程的 `a0`。现在咱们准备的是子进程的 `a0`，里面放的是刚刚写好字符串的栈地址。等到 `UserStart` 调用 `Main(args)` 的时候，它看到的自然还是 `old`。哪怕您把父进程原来的 `label` 整个改掉了，子进程的栈也不会跟着改。

如果您只看到 `new: parent` 就报错了，咱们就从最后一行的 `space` 往回查。传给 `map_stack` 的是新建的地址空间吗？要是写进了父进程的地址空间，子进程上哪儿去读？您再核对 `context.args.first` 里放的是不是新栈上的地址。如果您看到的字母后面跟了一串不认识的字符，就回头查查复制的长度是不是 `length + 1`。实验结束后请您把父程序的 `Main` 恢复成[开头会试着启动 missing 的版本](./01-spawn.md)，咱们还要拿它看一次运行顺序。

## 为什么 parent 的字排在前面？

您顺着 `run_slice` 里的 `while` 往下看，`Spawn` 回来的时候，`hello` 已经就绪了，而 `parent` 还在运行。咱们没有改动 `parent` 的状态，下一次 `RunUser` 恢复的还是它。一直到 `Yield` 把它改成了就绪，内核才回到外面的循环挑选下一个进程。所以咱们看到 `parent: spawned` 排在了 `hello from user` 前面。

那咱们能拿 `Yield` 当等待用吗？请您在 `parent.cpp` 里找到启动 `hello` 的那句，暂时沿用原来的变量名，把它换成下面的写法。咱们保留上一站 `worker` 末尾的 `return 0`，再跑一次刚才的 `run`：

```cpp
const long kHello = Spawn("worker", "child");
```

```text
parent: spawned
child: running
parent: resumed
child: resumed
all processes reaped, free pages: 256
```

这下您看出来了，`parent` 都打完字了，`worker` 还没从它自己的 `Yield` 回来。请您把这次改动还原。咱们得给 `parent` 另外找一种状态，只要它等的 `worker` 还没退出，哪怕轮到了也不能运行。咱们接着写[等待指定子进程的 Wait](./03-wait.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="The Open Group" title="POSIX: wait, waitpid（对照直接子进程的限制）" url="https://pubs.opengroup.org/onlinepubs/9699919799/functions/waitpid.html" />
</ReferenceCard>

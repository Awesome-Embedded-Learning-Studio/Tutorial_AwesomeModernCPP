---
title: "子进程已经退出了，僵尸进程还留着什么？"
description: "让 hello 在 Wait 之前退出，重现丢失退出码的错误，分开验证地址空间释放和进程表项回收的时机。"
chapter: 8
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 子进程已经退出了，僵尸进程还留着什么？

咱们[上一回拿到了 37](./03-wait.md)，笔者想把好不容易写通的 `Wait` 再试一回。等 `worker` 退出了，咱们再启动一个更简单的 `hello`。您看它连 `Yield` 都没写，打印一句话就返回了 `0`。那咱们等它退出总该更省事吧？

## 咱们故意晚一点再问

请您回到 Ubuntu 终端，打开刚才写的父程序：

```bash
cd ~/cppos-lab/mine
nano user/diagnostics/parent.cpp
```

咱们把 `Main` 里检查 `worker` 的那几行都留着。您往下翻到函数末尾，刚才打印出 `37` 的地方就挨着返回语句：

```cpp
    Print("wait: status 37\n");
    return 0;
```

咱们就在上面两句中间插入下面的代码：

```cpp
    const long kHello = Spawn("hello");
    if (kHello < 0 || Yield() != 0) {
        return 1;
    }
    const long kResult = Wait(kHello);
    if (kResult == -1) {
        Print("parent: Wait returned -1\n");
    }
    if (kResult != 0) {
        return 1;
    }
    Print("parent: got zero\n");
```

笔者把 `Wait` 的返回值存进了 `kResult`，因为咱们想对同一次调用得到的值做两次判断。要是您在两个 `if` 里面分别写一次 `Wait(kHello)`，那可就真的去收了两次退出码，下一篇咱们还要专门试这个问题。

请您在 Ubuntu 终端重新启动内核，咱们仍然用上一回只会当场交付退出码的 `finish`。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target run
```

```text
child: running
child: resumed
wait: status 37
hello from user
parent: Wait returned -1
panic: initial process failed
```

咱们刚刚还看见 `hello` 打招呼，怎么一问它的退出码就找不到了？请您把刚才加进去的 `|| Yield() != 0` 去掉，只留下创建失败的判断 `if (kHello < 0)`。等咱们重新跑了一次，笔者这里最后三行就变成了：

```text
hello from user
parent: got zero
all processes reaped, free pages: 256
```

两回咱们跑的 `hello` 明明一模一样。您看看有 `Yield` 的那一回，`parent` 让出了处理器，内核把它改成了 `kReady`，接下来选中了 `hello`。等 `hello` 调用 `Print` 的时候，咱们又回到了内核。可 `Write` 改过 `hello` 的状态吗？您看 `run_slice` 里的循环，`hello` 的状态还是 `kRunning`，所以接着运行的仍旧是它。一直到它执行了 `Exit(0)`，`parent` 都没机会从刚才的 `Yield` 返回，更别提后面的 `Wait` 了。

这时候请您翻到上一回的 `Processes::finish`。咱们确实找到了父进程，可它的状态是 `kReady`，没进交付退出码的那个 `if`。咱们再往下走就只剩最后一句了：

```cpp
caller.state = State::kFree;
```

您看，`hello` 在表里占的位置就这么空出来了。好不容易又轮到了 `parent`，它拿着 `hello` 的编号来找，咱们写的 `find` 恰好把这个位置跳了过去。

您把 `|| Yield() != 0` 恢复回来，咱们就拿刚才会报错的程序继续做。要是删掉它就不管了，父进程就得赶在子进程退出之前调 `Wait` 才能拿到想要的结果。等下一站咱们允许定时中断打断用户程序，父进程连什么时候能执行到 `Wait` 都未必能自己决定了。

## 进程不运行了，还得给它留着栈吗？

请您翻回 `boot/user.cpp`，看看咱们在 `UserStart` 里是怎么把返回值交出去的：

```cpp
Exit(Main(args));
```

执行到 `Exit` 的时候，`Main` 已经把整数返回了。既然内核已经从寄存器里拿到了这个数，咱们还有什么理由回到 `hello` 的地址空间里，再去它的栈里取一次 `0` 呢？

咱们来分一下哪些东西还用得上。过一会儿 `parent` 交给内核的是进程编号，咱们得靠 `pid` 找到原来的进程，靠 `parent` 确认来问的是它的父进程。接着要交出的是一个整数，咱们就在进程表里多留个 `long` 存退出码。至于 `hello` 的指令、参数和栈，咱们不会再恢复这个进程去执行指令了，它自己占用的页这时候就可以还了。

进程已经退出了，父进程还没取走它的退出结果，咱们就叫它**僵尸进程**（zombie）。您要是在 Linux 的手册里查 `wait`，也能看到内核为已经终止的子进程留下编号、终止状态和资源用量等信息的说明。咱们的 `Process` 是个固定大小的对象，改了状态以后，名字和寄存器副本占的那点空间也还在。咱们没专门把对象缩小，可原来的用户栈已经还回去了。<RefLink :id="1" preview="Linux wait(2) 的 NOTES 解释了为什么退出后还会占用进程表项。" />

请您打开 `kernel/process/process.hpp`，在 `State` 枚举里刚写的 `kWaiting` 下面补上：

```cpp
    kZombie,
```

咱们再往下找到 `struct Process`，把存退出码的成员加在 `waiting_for` 下面：

```cpp
    long status = 0;
```

咱们用状态来判断有没有可以领走的退出码。要是您拿 `status != 0` 来判断，眼前的 `hello` 可怎么办？咱们等的恰好就是零呀。

## 轮到子进程退出的时候

请您打开 `kernel/process/process.cpp`，把上一回的 `Processes::finish` 整个换成下面这个版本。咱们从 `auto* parent` 往下看，前头多出来的循环稍后拿 `parent` 自己退出的情形再走一次。

```cpp
void Processes::finish(Process& caller, long code) {
    caller.space.reset();
    for (auto& child : slots_) {
        if (child.state != State::kFree && child.parent == caller.pid) {
            child.parent = process::kNoParent;
            if (child.state == State::kZombie) {
                child.state = State::kFree;
            }
        }
    }
    auto* parent = find(caller.parent);
    if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
        parent->context.args.first = code;
        parent->waiting_for        = 0;
        parent->state              = State::kReady;
    } else if (parent) {
        caller.status = code;
        caller.state  = State::kZombie;
        return;
    }
    caller.state = State::kFree;
}
```

咱们拿 `worker` 来试。父进程已经在等了，等的也正好是它，咱们就把 `37` 写进父进程保存的 `a0`。您看，走完了写返回值的分支，咱们还会执行函数末尾的赋值，把 `worker` 的位置改成 `kFree`。哪怕这时调度器还没选中刚刚就绪的父进程，退出码已经有了去处，咱们也就不用再给 `worker` 留一个待回收的位置了。

您再拿 `hello` 试试。它的父进程还在表里，可父进程的状态明明是 `kReady`。咱们就把 `0` 存进 `hello` 自己的 `status`，再把它的状态改成 `kZombie`。笔者特意在这里写了个 `return`。您要是把它漏了，下面那句立刻就会把刚写进去的 `kZombie` 改回 `kFree`，咱们又得看到开头的 `Wait returned -1` 了。

请您再留意一下第一句 `caller.space.reset()`。不管后面走的是哪个分支，咱们一进函数就把退出者的地址空间释放了。`Space` 里面持有根页表的 `root_` 交给了 `ReleaseTree` 清理，用户页和页表页也就都回到了页池。进程表是内核自己保管的，所以咱们往 `caller.status` 里写值的时候，不需要再去访问刚刚释放的用户页。

::: warning
咱们能在这里释放页表，是因为已经从 `RunUser` 返回了。请您翻开 `kernel/device/rv64/trap.S`，顺着 `from_user` 往下看两条跟页表有关的指令。咱们把 `satp` 清了零，接着还执行了 `sfence.vma`。不要把 `reset()` 挪到还在使用那棵页表的地方，更不能在 `wait` 里释放正等着恢复运行的父进程的地址空间。
:::

## 要是父进程比子进程还早退出呢？

咱们试着把角色调过来，这回执行 `finish` 的是 `parent`。假定它启动了两个子进程，其中一个已经退出了，而另一个才刚刚就绪。要是您只顾着给 `parent` 自己找父进程，那个已经退出的子进程怎么办？能取走结果的进程都没了，咱们还要给它一直留着位置吗？

所以咱们还没去找退出者的父进程，就得在表里找出退出者的孩子。您再看开头那个循环，咱们跳过空位以后，拿每个进程记下的父进程编号跟退出者的编号比：

```cpp
if (child.state != State::kFree && child.parent == caller.pid) {
```

还活着的子进程，咱们把它的父进程编号改成 `0`，它该怎么运行还怎么运行。等它自己退出了，`find(0)` 当然找不到父进程，咱们就会走到函数末尾腾出位置。已经变成 `kZombie` 的子进程，咱们这次直接把位置改成空闲就好了，因为它已经调过 `Exit` 了。

> 要是您熟悉 Linux，可能还会问谁来收养这些没了父进程的孤儿进程。这里咱们没写收养的功能，开机运行的 `parent` 也可以比子进程更早退出。把父进程编号改成零是咱们这个小内核自己的做法。

## 父进程回来取结果

咱们还得把 `process.cpp` 里的 `Processes::wait` 也换掉。您想想，要是只改了 `finish`，`find` 现在倒是能找到 `hello` 了，可旧版 `wait` 一看找到了，就让父进程进入了等待。一个已经退出的子进程，还能再来唤醒它吗？

```cpp
void Processes::wait(Process& caller, long child) {
    auto* target = find(child);
    if (!target || target->parent != caller.pid) {
        caller.context.args.first = UINTPTR_MAX;
    } else if (target->state == State::kZombie) {
        caller.context.args.first = target->status;
        target->state             = State::kFree;
    } else {
        caller.waiting_for = child;
        caller.state       = State::kWaiting;
    }
}
```

您看中间那两行，这回正在运行的就是父进程，咱们把现成的结果写进它的寄存器副本，再把 `hello` 的位置空出来就可以了。咱们从头到尾都没改过 `caller.state`，它的值仍是 `kRunning`，所以不必绕回外层再请调度器选一次。至于子进程的 `space.reset()`，刚才已经在退出时做过了。

现在请您保留开头那次 `Yield`，回到 Ubuntu 的终端重新运行内核：

```bash
cmake --build build-08 --target run
```

咱们又能看见 `parent: got zero` 了。可光看最后的 `256`，只能说明关机前页都还了。要是偏偏等到 `Wait` 才还，又该怎么看出来呢？

## 在 Wait 之前数一次空闲页

笔者想请您单独留个副本做这个实验，免得往正文里的内核一直加打印语句。咱们只复制源文件和构建配置，到了新目录再生成 `build-08`。要是 `mkdir` 提示已经有了 `wait` 目录，您给实验换个新名字，下面用到这个名字的路径也得一起改。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/wait && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/wait/
cd ~/cppos-lab/lab/wait
pwd
```

请您确认目录末尾是 `lab/wait`，再打开副本的 `kernel/core/dispatch.cpp`。咱们找到 `Kernel::run` 里的 `while`，循环体里原来只有这么一句：

```cpp
        run_slice(*current);
```

请您紧跟着它加上下面的打印，别写到循环的右花括号外头去。这样每回 `run_slice` 返回的时候，咱们都能数一遍页，顺便看看刚才运行的进程是不是已经成了僵尸进程。

```cpp
        Print("pid ");
        Decimal(current->pid);
        Print(current->state == State::kZombie ? " zombie, free " : " other, free ");
        Decimal(Pages::self().available());
        Print("\n");
```

副本里的 `build-08` 是新建的。您要是手动指定了 OpenSBI，别忘了在配置命令末尾加上 `-DCPPOS_SBI=`，等号后面仍然填固件文件的绝对路径。用 `default` 的话就不用改了。

```bash
cd ~/cppos-lab/lab/wait
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-08 -G Ninja
cmake --build build-08 --target run
```

笔者在模拟器里跑出来的是下面几行。您编出来的映像大小可能和笔者的不一样，咱们要比较的是同一次开机里两次退出之后的空闲页数。

```text
pid 1 other, free 236
child: running
pid 2 other, free 236
child: resumed
pid 2 other, free 246
wait: status 37
pid 1 other, free 236
hello from user
pid 3 zombie, free 246
parent: got zero
pid 1 other, free 256
all processes reaped, free pages: 256
```

咱们从第一行的 `236` 开始数。这时候 `parent` 已经创建了 `worker`，又因为调用了 `Wait` 而暂停运行，内核才回到了调度循环。`worker` 主动让出处理器的时候，咱们又数到了 `236`，因为它接着还要用自己的栈。等串口打出了 `child: resumed`，咱们才看见空闲页多了十页。

请您再看看 `pid 2 other, free 246`。程序里写的 `other` 只能说明状态不等于 `kZombie`，怎么知道这个位置已经空出来了呢？咱们看看后面紧跟着的 `wait: status 37`，父进程收到了 `37`，说明刚才走的是直接交付的分支。您回到 `finish` 的代码里就能看到这个分支走到了末尾的 `kFree`。哪怕位置已经空出来了，`current->pid` 里留的还是 `2`，所以咱们仍然能把它打印出来。

等到 `parent` 又启动了 `hello`，咱们看见空闲页回到了 `236`。`hello` 退出的时候，空闲页又回到了 `246`。可您看前面写的是 `pid 3 zombie`，而且打印的时候父进程还没从 `Yield` 返回，哪里来得及取退出码呀？咱们两次数到的都是 `246`，因为两次都只有父进程还占着自己的页。至于能不能把进程表里的位置交给下一个新进程，光数页可就看不出来了。

## 页还够用，怎么启动不了 hello 了？

咱们在 `lab/wait` 里再试一次。请您保留刚加的数页代码，打开副本里的父程序：

```bash
nano user/diagnostics/parent.cpp
```

这回咱们只把 `Main` 换成下面的函数。开机进程占了一个位置，咱们让余下七个位置都留给已经退出的 `hello`，等到表里没空位了才调 `Wait`。

```cpp
int Main([[maybe_unused]] const char* args) {
    long children[7]{};
    for (auto& child : children) {
        child = Spawn("hello");
        if (child < 0 || Yield() != 0) {
            return 1;
        }
    }
    if (Spawn("hello") != -1) {
        return 1;
    }
    Print("parent: no slot\n");
    if (Wait(children[0]) != 0) {
        return 1;
    }
    const long next = Spawn("hello");
    if (next <= children[6] || Wait(next) != 0) {
        return 1;
    }
    Print("parent: reused slot\n");
    return 0;
}
```

请您确认终端仍然在 `~/cppos-lab/lab/wait`，再运行副本里的内核。笔者这里从最后一个僵尸进程开始，串口打印的是：

```bash
cmake --build build-08 --target run
```

```text
pid 8 zombie, free 246
parent: no slot
pid 1 other, free 236
hello from user
pid 9 other, free 246
parent: reused slot
pid 1 other, free 256
all processes reaped, free pages: 256
```

您看，页池里明明还有 `246` 页是空闲的，可 `spawn` 找遍了八个位置也没找到 `kFree`，所以连装载映像的机会都没有。咱们只取走了 `children[0]` 的结果，腾出一个位置就又能启动 `hello` 了。这个新进程拿到的是 `9`，原来的编号 `2` 并没跟着位置一起给它。等到父进程自己退出的时候，咱们刚加的循环还得替剩下六个僵尸进程腾出位置，少了这段代码就会看到 `panic: unreaped process`。

您在 `parent: no slot` 下面找一找，后来有没有打出 `parent: reused slot`？要是少了后面那一行，咱们就回去查 `wait`。取走了 `status` 以后，它有没有把 `hello` 的位置改成 `kFree`？要是每次打印 `zombie` 空闲页都少了一截，您就得回头看 `finish` 了，是不是把 `space.reset()` 放到了提前返回的分支后面？咱们只改了实验副本，原工程里的 `parent` 仍然只启动两次程序。

请您做完实验后敲 `cd ~/cppos-lab/mine` 回到原工程。咱们去[用同一个编号再等一次](./05-reap.md)，顺便看看父进程同时有两个子进程的时候，较早退出的子进程能不能把父进程叫醒。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Linux man-pages" title="wait(2): NOTES" url="https://man7.org/linux/man-pages/man2/waitpid.2.html" />
</ReferenceCard>

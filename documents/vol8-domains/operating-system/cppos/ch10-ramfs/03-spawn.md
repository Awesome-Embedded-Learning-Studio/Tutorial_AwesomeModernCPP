---
title: "启动进程时，内核改去目录里找程序"
description: "把目录放进 Kernel，开机登记 kPrograms，分别改好初始进程和用户 Spawn 的查找路径，再给 hello 起个只在目录里才有的名字。"
chapter: 10
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 启动进程时，内核改去目录里找程序

上回咱们在 Ubuntu 上给同一份内容起了好几个名字。现在笔者打算给 `hello` 再起一个名字叫 `hi`。咱们不建 `hi.cpp`，自然也就没有 `hi.elf` 可供内核装入了。那咱们让父进程执行 `Spawn("hi")`，串口上能不能照样出现 `hello from user`？

笔者想做这个实验是有点私心的。假如咱们今天写完了代码，重新启动了一次，原来的程序全都跑通了，您怎么知道内核已经改去问刚写完的 `RamFs` 了？`kPrograms` 可还好好地留着呢。万一咱们忘了换掉一个 `find_image`，平时用的名字又恰好两边都有，恐怕要等好久才知道改漏了。

## 目录该交给谁保管

您打开 `boot/kernel.cpp`，咱们在 `KernelMain` 里只用了这么一句话就启动了整个系统：

```cpp
Kernel{}.run("parent");
```

咱们头一次查目录就是在 `run` 里找 `parent`。等 `parent` 要启动 `worker` 的时候，咱们又得查一遍同一个目录。您要是单独写个函数做开机登记，在里面定义一个普通的局部变量 `RamFs files;` 会怎么样？等最后一个程序登记好了，刚一返回咱们就把整个目录丢了。

您当然可以把目录放进 `run` 的局部变量里，不过 `system_call` 里也要用它，咱们还得想办法把它一路传进去。笔者干脆把它跟进程表放在一块儿。您看那个临时的 `Kernel` 对象，C++23 里它会活到包含这次调用的完整表达式结束。只要 `run` 还没调度完所有的进程，咱们就能用它的两个成员。等它返回了，咱们也就要关机了。<RefLink :id="1" preview="C++ 临时对象在完整表达式结束时的销毁时机。" />

请您回到 Ubuntu，接着前两篇写的 C++23 工程改。下面的 `grep` 能帮咱们把还在用旧名字长度的地方找出来。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
grep -rnE 'process::kNameSize|kNameSize.*16|find_image' kernel test
nano kernel/core/dispatch.hpp
```

咱们现在打开的是 `kernel/core/dispatch.hpp`。您看下面的 `files_`，它跟进程表一样都是 `Kernel` 的成员。咱们在文件开头包含了目录的头文件，又给开机登记添了个 `mount_programs`，原来的几个函数声明都还在。

```cpp
#pragma once

#include "kernel/fs/ramfs.hpp"
#include "kernel/process/process.hpp"

class Kernel {
public:
    void run(const char* initial);

private:
    void               mount_programs();
    [[nodiscard]] long spawn(const Process& caller);
    void               system_call(Process& caller);
    void               run_slice(Process& current);

    RamFs     files_;
    Processes tasks_;
};
```

请您再看看刚才查出来的 `kNameSize`。咱们打开 `kernel/process/process_config.h`，怎么这里也写了一个 16？要是以后目录能存 24 字节的名字，而进程表只肯留 16 字节，那 `ls` 明明列得出来的程序，偏偏启动不了。咱们只删掉下面这一行：

```cpp
inline constexpr size_t kNameSize = 16;
```

您可别连 `kArgumentSize` 也一起改了。哪怕您给 `hi` 传很长一段话，程序的名字也还是两个字母。

请您打开 `kernel/process/process.hpp`，咱们紧接着 `trap.hpp` 加上这一行：

```cpp
#include "kernel/fs/fs_config.h"
```

咱们把 `Process` 最后一个成员的数组长度也改成从目录的配置里取：

```cpp
char name[fs::kNameSize]{};
```

这里咱们还得留一份名字。因为一会儿内核从用户空间取来的字符串只放在局部数组里，等 `spawn` 返回了，进程可能连一次运行的机会都还没轮到呢。往后 `ps` 打印的就是进程自己存下来的名字。

请您再打开 `test/process.cpp`，咱们在包含 `page_config.h` 以前也加上刚才那句 `#include`。您再往下翻到 `unpublished_process`。原来咱们用 16 个字母试一次应该失败的启动，再用 15 个试一次应该成功的启动。现在咱们只改计算长度用的常量名，您让下面两行留在各自原来的位置，中间的测试照旧保留。

```cpp
const std::string kTooLong(fs::kNameSize, 'x');
const std::string kLongest(fs::kNameSize - 1, 'x');
```

::: warning
别拿参照工程的 `test/process.cpp` 整个替换过来。您还记得[第八站让同辈进程误等](../ch08-wait/05-reap.md)的实验吗？咱们在 `wait_order` 里核对了第一个孩子的编号，紧跟着又让它去等第二个孩子了。您看看下面的代码还在不在：

```cpp
    Check(first->pid == kFirst);
    tasks.wait(*first, kSecond);
    Check(first->state == State::kRunning);
    Check(first->context.args.first == UINTPTR_MAX);
    Check(parent->state == State::kWaiting && parent->waiting_for == kSecond);
```

咱们自己加的是后四行，您在参照工程里找不到它们。您用 `diff` 比较时看到这点差别是正常的。
:::

## 开机时把表读完，往后只问目录

请您打开 `kernel/core/dispatch.cpp`。原来咱们直接包含的 `kernel/process/elf.hpp` 可以去掉了。可您别删掉 `kernel/process/program.hpp`，咱们还要读汇编给出的 `Program`。请您在包含 `timer.hpp` 的那一行下面添上这两行：

```cpp
#include "kernel/fs/fs_config.h"
#include "kernel/fs/ramfs.hpp"
```

接着咱们往下找，程序表的声明还得留着：

```cpp
extern "C" const Program kPrograms[];
```

您看声明后面的匿名命名空间，里面只写了一个 `find_image`。咱们从 `namespace {` 一直删到跟它配对的右花括号，再把下面的函数写到这里就行了：

```cpp
void Kernel::mount_programs() {
    for (const auto* program = kPrograms; program->name; ++program) {
        Require(files_.mount(program->name, program->image), "image directory");
    }
}
```

咱们还是以空指针作为表尾，每次循环都跨过一个完整的 `Program`。这回遇见第一个合格的程序也不能提前结束了，因为哪怕排在第一位的就是 `parent`，后面照样还可能有一个同名的。只要有一次登记失败了，您会看到 `Require` 打出 `panic: image directory`，随后系统就关机了。这里咱们没有把前面登记过的几项挨个删掉，因为咱们连第一个用户进程都没创建，根本不会有人接着用目录里的程序了。

您再往下找，原来的 `Kernel::spawn` 整个换成下面这个。`system_call` 里面的 `case Call::kSpawn` 不动，所以用户程序还按原来的办法发起调用。

```cpp
long Kernel::spawn(const Process& caller) {
    char        name[fs::kNameSize];
    char        arguments[process::kArgumentSize];
    const auto& args = caller.context.args;
    if (!caller.space.string(name, args.first, sizeof(name)) ||
        !caller.space.string(arguments, args.second, sizeof(arguments))) {
        return -1;
    }
    return tasks_.spawn(caller.pid, files_.find(name), name, arguments);
}
```

请您把 `args.first` 当成用户程序眼里的地址来读。调用者说这是名字的地址，可咱们现在执行的是内核代码，凭什么按这个数就能读到调用者的字母？所以咱们还得请 `caller.space.string` 顺着调用者的页表去读。咱们每次取一个字节，遇到零就算取完了。假如名字的头几个字母正好挤在一页末尾，而下一页又没有映射，那么读下一页的第一个字节就会失败，咱们连目录都不去查。

那要是您给了十六个字母，连同后面的零都能读呢？咱们只给 `name` 留了十六个位置，读完最后一个字母就把数组填满了。因为没读到结尾的零，`string` 还是会告诉咱们读取失败。等名字传到 `valid_name` 的时候，咱们已经能在内核里从头读到字符串末尾了。它要管的是名字里有没有斜杠之类的事情。

那要是您给了一个合格的名字 `missing`，只是目录里没有它呢？您看最后一行，咱们甚至没在这里写 `if`。`files_.find` 交回一个空的 `Image`，进程表如果找到了空位，就把查找的结果交给 `LoadUser`。接下来 `ParseElf` 连文件头需要的 64 字节都取不到，自然不会建立新的地址空间。上回咱们用过的三个字节也是在这里过不了检查。ELF 的文件头和可装入的段究竟长什么样，您可以翻一下第五站的代码。<RefLink :id="2" preview="ELF 文件头中的标识、入口地址和程序头表位置。" />

您回到 `Processes::spawn` 里看看，咱们什么时候才给下一个进程编号加一？得等 `publish` 成功了才行。失败时进程表没有多出一条能调度的记录，调用者拿到了 `-1`，换个名字就可以再试了。您看刚才开机登记失败就得关机，这回怎么宽松多了？因为这次出错的是用户交来的一次请求，咱们还得让父进程回去接着跑。

## 谁来启动还没有父进程的 parent

请您找到文件末尾的 `Kernel::run`，换成下面的写法。笔者把后面回收页的检查也一起列出来，免得您改完了开头，忘记保留第九站留下的检查。

```cpp
void Kernel::run(const char* initial) {
    mount_programs();
    Require(
        tasks_.spawn(process::kNoParent, files_.find(initial), initial, "") == process::kInitPid,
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

您看，`initial` 是咱们开头在 `KernelMain` 里传进来的 `"parent"`。咱们连第一个用户进程都还没创建，当然也就没有 `caller.space` 可以读。所以咱们直接把内核自己的字符串交给 `files_.find`。您再看传给 `spawn` 的头一个参数，咱们用 `kNoParent` 表示它没有父进程。等 `spawn` 返回了，咱们还要核对新进程的编号是不是 1。如果您把 `mount_programs()` 放在 `Require` 后面，第一次查的就是一份空目录，您会看到 `panic: initial process`。

咱们还得让链接器找到新写的几个函数。请您打开根目录下的 `CMakeLists.txt`，咱们要找的是 `set(PORTABLE_SOURCES`。咱们往下翻到 `process.cpp`，把末尾的右括号挪到新添的那一行。因为目录的实现用不到串口，咱们在 Ubuntu 和 RISC-V 上都能用它。

```cmake
    kernel/process/process.cpp
    kernel/fs/ramfs.cpp)
```

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
tail -n 5 build-10/kernel.elf.serial.log
```

这一次咱们还没有加入新的命令，您应该能在末尾看到第九站留下的这些字：

```text
busy: begin
mark: running
busy: end
test: both children exited
all processes reaped, free pages: 256
```

要是链接器报了 `undefined symbol`，您看看后面跟的是哪个函数。要是缺了 `RamFs::mount` 或 `RamFs::find`，咱们就回头核对刚才两行和右括号的位置。咱们虽然还没写 `list`，不过现在也没有地方调用它，所以咱们暂时不用给它编一个假的返回值。

## 试试只在目录里才有的 hi

咱们给这次实验单独留一份源码，因为下一篇还要接着改 `mine` 里的工程。请您在 Ubuntu 里敲下面的命令。假如 `alias` 目录已经有了，请您另外取个名字，后面几处用到它的地方也跟着换。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/alias && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/alias/
cd ~/cppos-lab/lab/alias
pwd
```

请您确认目录末尾是 `lab/alias`，再编辑副本里的 `kernel/core/dispatch.cpp`。咱们把下面这句加在 `mount_programs` 里，就放在 `for` 循环结束的右花括号后面。您可别把它放进循环里，因为咱们得等 `hello` 登记好了才能去查它。

```cpp
    Require(files_.mount("hi", files_.find("hello")), "alias");
```

请您再打开副本里的 `user/diagnostics/parent.cpp`，找到启动 `hello` 的那次 `Spawn`。咱们只把参数 `"hello"` 换成 `"hi"`，再用同一份启动测试看看输出跟原来的还一不一样。

```bash
cd ~/cppos-lab/lab/alias
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
grep -a 'hello from user' build-10/kernel.elf.serial.log
grep 'name_hi:' build-10/kernel-programs/images.S || echo 'no name_hi in images.S'
```

笔者这里最后两条命令给出的是：

```text
hello from user
no name_hi in images.S
```

这就有意思了。您在汇编里找不到 `hi`，父进程却用它把 `hello` 跑起来了。要是您看到了 `panic: alias`，就查查加的那句是不是放早了。要是登记过去了，父进程里的 `Spawn` 却失败了，请您回头看看 `Kernel::spawn` 最后一行是不是还在调用旧的查找函数。

做完实验您敲 `cd ~/cppos-lab/mine` 就回来了。咱们接着在没有 `hi` 的工程里[写出 ls](./04-ls.md)，这回终于能请运行中的内核把登记好的名字念给咱们听了。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Lifetime: temporary object lifetime" url="https://en.cppreference.com/w/cpp/language/lifetime.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Header" url="https://gabi.xinuos.com/elf/02-eheader.html" />
</ReferenceCard>

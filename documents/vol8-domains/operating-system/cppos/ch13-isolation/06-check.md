---
title: "让 check 连着创建子进程，再试一次刚好越界的读写"
description: "扩充用户态自检程序，检查父子各自的变量、进程名额、只能取一次的退出结果，以及跨过用户空间上界的缓冲区。"
chapter: 13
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

# 让 check 连着创建子进程，再试一次刚好越界的读写

上回咱们连续结束了三个出错的进程，`hello` 也照常打出了招呼。不过您算算，进程表里的八个位置，扣掉 `init` 和 Shell 占的两个，就算前面每回都忘了把一个位置还回来，咱们是不是还有地方再放一个 `hello`？

所以笔者想把第一篇写的 `check` 请回来。上次它创建了一个孩子，等孩子退出就说检查通过了。这回咱们让它把孩子的进程号都记下来，等到内核不肯再给它创建孩子了，才挨个去取孩子的退出码。您猜它能记下几个编号？

笔者这里看到的是：

```text
cppos> check
child slots: 5
check: ok
```

可程序里真正试着去创建的孩子远不止五个。咱们要看看同一个孩子的退出结果会不会被领走两回，还要把它空出来的位置反复拿去创建新进程。至于最末尾的 `ok`，得等几个故意给错地址的系统调用也试过了才肯打印。

## 给目录挂一份只有两个字节的内容

请您打开 Ubuntu，回到自己一直往下写的工程。咱们这回要改两处 C++23 代码，给内核的目录添个小文件，再让用户程序 `check` 去读里面的内容。咱们不用再往构建清单里添程序了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/core/dispatch.cpp
```

请您找到 `Kernel::mount_programs`，在原来的 `for` 循环外面加上最后两句。要是写到了循环里面，咱们每登记一个程序就会再登记一遍 `sample`，第二回就重名了。

```cpp
void Kernel::mount_programs() {
    for (const auto* program = kPrograms; program->name; ++program) {
        Require(files_.mount(program->name, program->image), "image directory");
    }
    static constexpr unsigned char kSample[] = {'a', 'b'};
    Require(files_.mount("sample", {.data = kSample, .size = sizeof(kSample)}), "sample");
}
```

咱们第十站拿三个字节的 `ELF` 试过，`mount` 收下了这几个字节，装载器可不认这么短的程序。现在您在目录里也能看见 `sample`，里面放的只有 `a` 和 `b`，末尾连字符串的结束符都没有。笔者给数组加上了 `static`，因为 `RamFs` 借用的是原来数组里的字节，等 `mount_programs` 返回了，后面的 `check` 还得读它。<RefLink :id="1" preview="C++ 静态存储期的局部变量在离开函数后仍保有存储。" />

为什么不等开机以后，咱们自己敲 `write sample ab`？您看上回串口脚本的后半段，咱们还故意把能写的文件位置全占满了。用 `mount` 挂进去的 `sample` 算的是只读内容的名额，没占八个可写文件的位置。即便目录里一个新文件都写不进去了，咱们也有确定的两个字节可以读。更方便的是，`RamFs::write` 不许改借来的内容，咱们不用担心上一次测试把样本换掉了。

## 父进程还没拿到结果，孩子的位置能腾出来吗？

请您打开 `user/diagnostics/check.cpp`，保留开头的头文件和匿名命名空间里的 `g_probe`、`kParentValue`、`kChildStatus`。下面几段都写在 `kChildStatus` 之后、匿名命名空间结束的右花括号以前。写完了咱们再到外面换掉 `Main`。

```cpp
class ChildBatch {
public:
    [[nodiscard]] bool run();

private:
    static constexpr size_t kLiveProcesses = 3;
    static constexpr size_t kMaxChildren   = process::kProcessCount - kLiveProcesses;
    static_assert(kMaxChildren > 0 && kMaxChildren <= '9' - '0');
    long   children_[kMaxChildren]{};
    size_t count_ = 0;
};
```

刚开机的进程表里只有 `init` 和 Shell，怎么咱们一上来就扣掉了三个位置呀？可别忘了正在替咱们检查的 `check` 自己。它也占了一个位置，所以咱们用一个能放五个进程号的小数组就够了。后面笔者打算用一个字符显示数量，所以这里还请编译器检查最大的数能不能用一位十进制数字表示。哪天您把进程表改大了，连打印数量的地方也得跟着改。

请您紧接着这个类写 `run`。刚才算出来的是最多能存几个编号，至于这次真正创建了几个，咱们让 `count_` 自己去数。

```cpp
bool ChildBatch::run() {
    while (count_ < kMaxChildren) {
        const long kPid = Spawn("check", "child");
        if (kPid < 0) {
            break;
        }
        children_[count_++] = kPid;
    }
    if (count_ == 0) {
        return false;
    }
    const long kExtra = Spawn("check", "child");
    bool       passed = kExtra == -1;
    if (kExtra >= 0) {
        Wait(kExtra);
    }
    for (size_t i = 0; i < count_; ++i) {
        const long kStatus = Wait(children_[i]);
        const long kRepeat = Wait(children_[i]);
        if (kStatus != kChildStatus || kRepeat != -1) {
            passed = false;
        }
    }
    if (!passed || g_probe != kParentValue) {
        return false;
    }
    const char kCount[] = {static_cast<char>('0' + count_), '\n', '\0'};
    Print("child slots: ");
    Print(kCount);
    return true;
}
```

您在头一个循环里能找到 `Wait` 吗？要是咱们创建一个就等一个，进程表里只要多留一个能用的位置，咱们反复用它也能跑完五回，哪里还量得出同时能容下多少个呀。现在咱们只存编号，直到循环结束都没来收孩子的结果。

那要是中途时间片用完了，孩子自己跑起来又退掉了，咱们岂不是白忙了？您回想第八站的 `kZombie`，孩子的页确实已经可以还给页池了，可它的父进程还在，又没来领孩子的退出码，内核就得把孩子的记录留在表里。只要咱们还没 `Wait`，空出来的页可以给别人用，进程表里的位置却不行。

要是咱们一个孩子都没能创建出来，后面的检查也就没法做了。只要存下了编号，不管是数组装满了还是 `Spawn` 提早失败了，咱们都要额外再试一回。这回笔者希望 `kExtra` 恰好等于 `-1`。假如意外创建成功了，笔者也不愿意直接丢下孩子就返回失败，所以还得 `Wait(kExtra)`。您再看下面的 `for`，即便中途有个孩子交来的退出码不对，咱们也只把 `passed` 改成 `false`，等数组里的孩子都等过了才报错。

每个编号咱们都等了两次。头一回拿的是孩子交回来的 37，第二回就该拿到 `-1` 了。因为孩子的结果一旦交给父进程，对应的记录就该空出来了。至于这回究竟是不是占满了八个位置，您别只看 `passed` 就下判断。页池里的页不够用也会让 `Spawn` 失败，而 `run` 并没有要求一定得有五个孩子。咱们还得在已知只有一层 Shell 的时候，从外面查它打出来的是不是 5。等会儿笔者就把这个要求写进串口测试。

## 归还以后再借三十二回

咱们把下面的 `check_reuse` 写在 `ChildBatch::run` 后面。您看，这回笔者倒是每生一个孩子，就立刻等它了。

```cpp
bool check_reuse() {
    constexpr unsigned kReuseRounds = 32;
    for (unsigned i = 0; i < kReuseRounds; ++i) {
        const long kPid = Spawn("check", "child");
        if (kPid < 0 || Wait(kPid) != kChildStatus || g_probe != kParentValue) {
            return false;
        }
    }
    return true;
}
```

咱们一共只有八个位置，要是连着三十二回都能创建出新的进程，肯定有位置用过不止一回了。您还记得第一篇让孩子进 `Main` 就做的检查吗？它得读到初值零才肯往下走，写进了 37 又得把读回来的数交给父亲。父亲每等完了一个孩子，又得在自己的 `g_probe` 里读到 73。就算原来占满进程表的几个孩子恰好都没看出问题，下一轮重新拿到别人用过的页，还能不能从零开始呢？这就是笔者愿意多跑几圈的原因。

当然，咱们这里没有记录每回到底拿到了哪一页。您可别把三十二次成功理解成已经逐页查过了整个页池。您再翻翻[第二站在 Ubuntu 上跑的页池测试](../ch02-frames/06-host-tests.md)。咱们在 `host.pages` 里把整个页池借空了，给每一页的末尾都写了个 99。等咱们逐页还完了，您看循环外面的 `take()` 又借了几页？咱们只借了一页，问问 ASan 这一页的开头能不能访问了。您再看紧跟着的 `page->words.back()`，咱们查的也只是这一页末尾的 99 有没有变回零。

## 给一个字节的地方，偏要传两个字节

请您在匿名命名空间结束以前再写一个函数。前面咱们让 `fault` 在用户态直接执行了访存指令，这回您看看，有哪一句真的去解引用了 `kLastByte`？

```cpp
bool check_buffers() {
    constexpr char      kFile[]   = "sample";
    constexpr size_t    kSize     = sizeof("ab") - 1;
    constexpr uintptr_t kLastByte = memory::kUserTop - 1;
    char                data[kSize];
    if (Load(kFile, data) != static_cast<long>(kSize) || data[0] != 'a' || data[1] != 'b') {
        return false;
    }
    return WriteAddress(kLastByte, kSize) == -1 && LoadAddress(kFile, kLastByte, kSize) == -1 &&
           LoadAddress(kFile, memory::kImageBegin, kSize) == -1;
}
```

笔者特意让开头的 `Load` 用一个正常的局部数组。`sizeof("ab")` 把结尾的零也算进去了，减掉一才是文件里的两个字节。咱们要求 `Load` 返回 2，数组里读到的还得确实是 `a` 和 `b`。您想想要是开头压根就没挂上 `sample`，后面的 `LoadAddress` 也能给咱们返回 `-1`，单看这个数反而会以为内核检查地址的代码写对了。

现在请您在纸上写下 `kUserTop` 的值 `0x800000`。咱们给用户栈留的最后一个字节在 `0x7fffff`，所以从这里取一个字节还在范围里，第二个字节却已经到了上界 `0x800000`。您看名字 `WriteAddress` 是要往终端写字，到了内核这边却得从用户内存里读字。`WriteConsole` 里的 `space.read` 发现整个范围不合法，还没走到送出第一个字符的 `Put`，咱们就该拿到 `-1` 了。

接下来的 `LoadAddress` 把方向掉过来了。咱们要把文件里的两个字节写回用户空间。`TransferFile` 在内核自己的数组里读到内容，还得请 `caller.space.write` 查查接收数据的地方。头一回咱们给的范围越过了上界，第二回的 `0x10000` 倒是在界内，可上回咱们试过这里是用户程序自己的代码页，页表里没给它写的权限。所以两回都得拒绝。

::: warning
请您保留 `WriteAddress` 和 `LoadAddress`，因为它们收的都是整数地址。咱们要试的是内核接到一个不合要求的范围，会不会安稳地返回 `-1`。用户程序没必要在 C++ 里面捏造一个能访问两个字节的数组，咱们更不该在内核里拿用户给的数字当作自己的指针直接读写。您要是看到 `check` 运行期间多了 `fault: pid`，就得查查哪里绕过了原有的 `Space::check`。
:::

## 接回第一篇的 Main

请您确认 `check_buffers` 后面还有结束匿名命名空间的 `}`，把外面的 `Main` 整个换成下面这样。开头判断孩子的地方还在，要是漏了这个判断，每个孩子也会跟着去创建它自己的孩子。

```cpp
int Main(const char* args) {
    if (g_probe != 0) {
        Print("check: nonzero bss\n");
        return 1;
    }
    if (args[0] != '\0') {
        g_probe = kChildStatus;
        return static_cast<int>(g_probe);
    }
    g_probe = kParentValue;
    if (Wait(process::kInitPid) != -1 || Wait(GetPid()) != -1) {
        Print("check: waited for a non-child\n");
    } else if (!ChildBatch{}.run()) {
        Print("check: slots or isolation failed\n");
    } else if (!check_reuse()) {
        Print("check: reuse failed\n");
    } else if (!check_buffers()) {
        Print("check: buffer validation failed\n");
    } else {
        Print("check: ok\n");
        return 0;
    }
    return 1;
}
```

您看 `g_probe = kParentValue;` 下面的两个 `Wait`。咱们连一个孩子都还没创建，怎么就想去等 `init` 和自己了？`init` 和 `check` 的进程号在表里都找得到，可谁也不是 `check` 的孩子。还记得咱们第八站检查父子关系的那句判断吗？靠着这个判断，两次 `Wait` 都该立刻把 `-1` 交还给咱们。否则 `check` 一旦把自己改成了等待状态，后面的错误消息也未必有机会打印。

请您回到 `test/boot.cmake`，找到上回写第九个文件 `ninth` 失败的那一行。咱们就在它下面加一行 `step(check ...)`，原来读 `probe` 的那一行还留着。您对照一下这三行的次序：

```cmake
step("write ninth x" "write: save failed")
step(check "child slots: 5" "check: ok")
step("cat probe" "keep\n")
```

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target check
grep -a -m1 -A4 '^cppos> check' build-13/kernel.elf.serial.log
```

```text
cppos> check
child slots: 5
check: ok
cppos> cat probe
keep
```

请您分清咱们刚才用了两处 `check`。在 Ubuntu 后面敲的是构建目标，它会请 CTest 把本地测试和两份内核的启动测试都跑一回。在 `cppos>` 后面敲的才是刚写完的程序。要是您在串口里读到的还是 `check: private pages ok`，得回头看看改的是不是 `mine` 里的 `Main`。要是已经打印了 5，后面却报了 `check: buffer validation failed`，咱们就把开头挂 `sample` 的地方和读写的方向重新对一遍。

那要是您在 `cppos>` 里又启动了一个 `shell`，里面的 `check` 又该打出几呀？笔者这里的 5 变成了 4，底下却照样打出了 `check: ok`。下一篇咱们就[进去看看到底多了谁](./07-exit.md)，再看看每回敲 `exit` 退掉的是谁。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Storage duration and linkage: static block variables" url="https://en.cppreference.com/w/cpp/language/storage_duration.html" />
</ReferenceCard>

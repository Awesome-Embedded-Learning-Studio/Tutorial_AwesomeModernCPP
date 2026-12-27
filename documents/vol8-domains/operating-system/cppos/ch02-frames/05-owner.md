---
title: "给 unique_ptr 配一个还页的删除器"
description: "让局部对象负责归还页框，在 Linux 上观察作用域内外的页数，再把删除器和失败检查接进内核。"
chapter: 2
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

# 给 unique_ptr 配一个还页的删除器

[上一篇的实验程序](./04-reuse.md)快结束的时候，咱们写了一句 `return pool.release(next) ? 0 : 4;`。要是笔者在循环里查出有个数不为零，想立刻 `return 5;` 呢？那就得在这个 `return` 前面再还一回页。再多一处能提早返回的地方，咱们又得惦记一回。

可您写局部变量的时候，什么时候操心过函数从哪儿返回，才好销毁这个变量呀？只要正常离开它所在的那对花括号，该执行的析构函数自然会执行。笔者想把还页的动作也安排在这里。

## 这一页可不能 delete

咱们照旧在 Linux 上试。请您回到手写工程，打开外面的实验文件。

```bash
cd ~/cppos-lab/mine
nano ../lab/owner.cpp
```

假如您用过 `std::unique_ptr<int>`，大概知道这个智能指针可以独自负责一个对象的清理。它通常怎么清理一个 `int` 呢？默认的删除器会对指针用 `delete`。可咱们从 `take` 拿回来的地址，指向的是 `g_pages` 里面的数组元素。咱们压根儿没单独 `new` 过这个 `Page`，对它用 `delete` 就是未定义行为了。<RefLink :id="1" preview="unique_ptr 使用删除器清理持有的对象，默认删除器与自定义删除器的区别。" />

好在 `unique_ptr` 后面的尖括号里还能再填一个类型。咱们拿它指定清理的时候该找谁。请您把下面这段写到 `owner.cpp` 开头。

```cpp
#include "kernel/memory/pages.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>

void Require(bool ok, const char* message) {
    if (!ok) {
        std::puts(message);
        std::abort();
    }
}

namespace {
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}
```

`Require` 是笔者给这个小程序加的检查。您看咱们传给它的头一个参数，正好就是 `release` 的返回值。要是页池不肯收下这次归还的页，咱们就调用 `std::puts` 打印原因，随后 `std::abort` 就把程序终止了。要是咱们在这里把错误放过去了，等下次借不到页的时候再来查，您上哪儿找是哪次归还出了错呀？

要是您对 `ReleasePage` 里面的 `operator()` 不熟悉，咱们可以在纸上把它当成两句来读。您用 `ReleasePage give_back;` 定义了一个对象，接下来却能把它当函数用了，写的就是 `give_back(page);`。这时咱们调用的正是 `give_back` 的 `operator()`，里面做的事还是上回那句 `release`。末尾的 `const` 表示不用改这个删除器自身，而 `noexcept` 表示不会有异常从这个函数里抛出去。

写了 `using` 之后，咱们用 `OwnedPage` 就能指代这整个类型。只要它手里还有一个非空的指针，析构函数就会把指针交给刚才的删除器。要是 `take()` 返回了空指针，析构时就不会调用删除器了。<RefLink :id="2" preview="unique_ptr 析构时何时调用 get_deleter()(get())。" />

## 一对花括号能差多少页

请您接着在 `owner.cpp` 末尾写 `main`。咱们暂且不往页里放东西，专门看看空闲页数什么时候变。

```cpp
int main() {
    auto& pool = Pages::self();
    {
        OwnedPage page(pool.take());
        Require(page != nullptr, "allocation");
        std::printf("inside: %zu\n", pool.available());
    }
    std::printf("outside: %zu\n", pool.available());
}
```

笔者把 `pool` 放在外面，因为出了内层的花括号，咱们还得用同一个页池再问一回。您找找 `page` 在哪儿定义，又在哪儿出了作用域。咱们在 `main` 里一次 `release` 都没写，您猜第二行会打出几？

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/owner.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/owner && ../lab/owner
```

笔者这里是：

```text
inside: 255
outside: 256
```

请您把内层那对单独的花括号去掉，保留里面的三行，咱们重新编译再跑一次。笔者这回看到第二行也成了 255。原来光去掉了一对花括号，`page` 的作用域就一直延伸到了 `main` 的末尾。等咱们打完第二行字才轮到 `page` 析构，您可别在 `printf` 前面又补上一句 `release`。试完请您把花括号添回来。

咱们刚才用到的手法叫 RAII，常见的译法是“资源获取即初始化”。拿到页的时候，咱们就用它初始化一个局部对象。以后哪怕您在花括号中间写了 `return`，正常离开作用域时也会调用它的析构函数。笔者尤其喜欢把范围写得小一点，下一段代码要再借页的时候，上一段用的页已经还了。

::: warning 谁负责还页，咱们只定一次
您用 `page.get()` 暂时取出了原始指针，负责还页的仍然是 `page`。要是咱们又把指针交给另一个 `OwnedPage`，或者拿着它手动还了页，等 `page` 析构的时候就要再还一次了。

还有个名字笔者想请您多看一眼。`page.release()` 交出来的是原始指针，智能指针自己变空了，可咱们写的删除器并没有执行。您此时去问 `pool.available()`，得到的还是 255。咱们得把指针交给 `pool.release(...)` 才算还页。<RefLink :id="3" preview="unique_ptr::release 交出原指针，随后智能指针为空。" />
:::

## 把检查失败的消息送到串口

刚才的 `std::puts` 和 `std::abort` 都用上了 Linux 程序的运行环境。回到内核里咱们也有现成的办法，报错用的是 `Print`，关机用的就是 `Shutdown`。请您回到第一站的控制台头文件。

```bash
cd ~/cppos-lab/mine
nano kernel/drivers/console.hpp
```

咱们在原来的 `Print` 和 `Shutdown` 之间添上检查函数的声明，原来的 `[[noreturn]]` 留给 `Shutdown`。

```cpp
void Require(bool condition, const char* message);
```

请您保存好头文件，再用 `nano kernel/drivers/console.cpp` 打开对应的实现文件。咱们在 `void Shutdown()` 的定义之前补上 `Require`。

```cpp
void Require(bool condition, const char* message) {
    if (!condition) {
        Print("panic: ");
        Print(message);
        Print("\n");
        Shutdown();
    }
}
```

您还记得[第一站用来检查关机的脚本](../ch01-boot/08-shutdown.md)吗？咱们现在就用脚本里约好的 `panic:` 报错。哪怕 QEMU 正常退出了，只要脚本在输出里找到了这个前缀，咱们这回的启动测试就过不去。

不过您别把 `Shutdown()` 当成了 `return`。关机可不会让调用它的函数逐层返回，没走到作用域末尾的局部对象也就等不到那次析构了。要是笔者把 `Shutdown()` 写进上面包着 `page` 的花括号里，关机以前谁来还这一页？所以等会儿咱们得走出花括号再去查页数，查完了才调用 `Shutdown()`。

## 把删除器带回内核

请您用 `nano boot/kernel.cpp` 打开内核入口。把开头的 `#include "kernel/drivers/console.hpp"` 换成下面这段，底下的 `extern "C" void KernelMain()` 和函数体暂时保留。咱们这次只拿刚才写的删除器，不把 Linux 实验里的 `Require` 带进来。

```cpp
#include <memory>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"

namespace {
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}
```

咱们给 `ReleasePage` 套上没写名字的 `namespace`，这个名字就留在 `boot/kernel.cpp` 里了。现在请您拿[第一篇给裸机指定的头文件路径](./01-headers.md)试着编译刚改过的源文件。咱们仍然只检查语法，暂时不用第一站的 CMake 配置。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -ffreestanding -fno-exceptions -fno-rtti -I. \
    -isystem "$CPPOS_RV64_CXX_HEADERS" \
    -isystem "$CPPOS_RV64_CXX_HEADERS/riscv64-elf/rv64imac/lp64" \
    -fsyntax-only boot/kernel.cpp kernel/drivers/console.cpp
```

如果您遇到找不到 `Require` 的错误，请看看是不是只在 `.cpp` 里写了定义，漏了头文件里的声明。要是两份文件都读完了，咱们还得试一件 `unique_ptr` 管不着的事。假如有人把 `get()` 拿到的地址存了下来，等页还了又去读，[下一篇咱们让 Linux 把读它的那一行找出来](./06-host-tests.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr::~unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/~unique_ptr.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::unique_ptr::release" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/release.html" />
</ReferenceCard>

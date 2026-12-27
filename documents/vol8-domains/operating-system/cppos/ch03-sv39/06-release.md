---
title: "销毁一棵页表，用户页按层归还，恒等映射的内存不释放"
description: "从两个 Space 占用的页数追到递归删除器，检查 reset、移动赋值和反复用尽页池时各自归还的页。"
chapter: 3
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

# 销毁一棵页表，用户页按层归还，恒等映射的内存不释放

[上回 `test_ranges()` 快结束的时候](./05-two-spaces.md)，咱们写了一句 `first.reset()`。请您猜猜它还给页池多少页。`first` 给用户程序映射了三页，自己还占了一页根表，内核的代码和数据又各映射了 2 MiB。要是把能从根表找到的内存全还回去，咱们只有 256 页的页池可装不下。

请您再想想 RV64 内核里的情形。咱们从根表第 2 项往下查，能找到从 `0x80400000` 开始的内核数据。上一站笔者就在这里找到了页池，连根表自己也是从里面借的。要是咱们顺着内核数据的映射去还页，会还掉什么？

## 哪一页是咱们借来的

咱们把 `first.create()` 和三次成功的 `first.map` 按顺序写出来。您记得上回还有一次故意重复的映射吧？它借到的数据页已经在失败返回时还了，所以不用算进去。

| 做完的调用 | 这次从页池留下的页 | `first` 一共占用 |
| --- | --- | ---: |
| `create()` | 根表和内核的中间表 | 2 |
| `map(0x1ff000, ...)` | 用户的中间表、第一张底层表和一张数据页 | 5 |
| `map(0x200000, ...)` | 第二张底层表和一张数据页 | 7 |
| `map(0x201000, ...)` | 放 `rx` 的页 | 8 |

您看最后两行，同样是多映射了一页，怎么一回借两页而另一回只借一页呢？因为 `0x200000` 用到了中间表的第 1 项，咱们得给它补一张底层表。等到 `0x201000` 就能接着用刚借的底层表了。

那内核映射的 4 MiB 到哪儿去了？咱们填叶表项的时候，只是把链接脚本里早就定好的地址编码写了进去，压根没向 `Pages::take()` 借过两块 2 MiB 的内存。您销毁哪棵树都用不着归还它们。可存放内核叶表项的中间表是 `create` 借来的，咱们得还。

您再看 `second`，它除了 `create` 只成功映射了一次 `0x200000`，用的是五页。所以两棵树都在时剩 `256 - 8 - 5 = 243` 页。等 `first.reset()` 还完自己借的八页，咱们应该能看到 251 页。可别光顾着数页呀，您还得能从 `second` 里读回原来的内容。

## 把这几笔减法交给程序算

请您用 `nano ~/cppos-lab/lab/release.cpp` 新建一个小实验，咱们让程序把刚才算过的页数打印出来。笔者特意在 `second` 的 `0x200000` 放了个 `B`，等 `first` 的树销毁了再去读它。

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstdio>
#include <utility>

int main() {
    auto& pool = Pages::self();
    auto show = [&pool] { std::printf("%zu\n", pool.available()); };
    {
        Space first;
        Space second;
        Check(first.create() && second.create());
        Check(first.map(0x1ff000, Access::kWrite));
        Check(first.map(0x200000, Access::kWrite));
        Check(first.map(0x201000, Access::kExecute, "rx", 3));
        Check(second.map(0x200000, Access::kWrite, "B", 2));
        show();
        first.reset();
        show();
        char byte{};
        Check(!first.read(&byte, 0x200000, 1));
        Check(second.read(&byte, 0x200000, 1) && byte == 'B');
        first.reset();
        Check(pool.available() == 251);
        const auto root = second.satp();
        Space next = std::move(second);
        Check(second.satp() == 0 && next.satp() == root);
        Check(first.create());
        show();
        first = std::move(next);
        Check(next.satp() == 0 && first.satp() == root);
        Check(first.read(&byte, 0x200000, 1) && byte == 'B');
        show();
    }
    show();
    Check(pool.available() == memory::kPageCount);
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/release.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/release && ../lab/release
```

笔者这里依次打印了 243、251、249、251、256。咱们刚才算出了前两个数，怎么第三个数又少了两页？请您留意两句带 `std::move` 的代码，笔者中间还调用了一次 `first.create()`。咱们给 `first` 重新借了根表和内核的中间表，所以空页数才从 251 降到了 249。

同样写了个等号，您看 `Space next = std::move(second)` 的开头还多了个类型名。咱们在这里才创建 `next`，用的是移动构造。原来由 `second` 管的树交给了 `next`，`second` 已经没有根了。请您看紧接着的检查，`second.satp()` 返回了 0，而 `next.satp()` 仍是刚才记下的 `root`。

到了 `first = std::move(next)` 就不一样了。要是您拿裸指针写赋值，直接把 `next` 的根地址填进 `first`，刚借的两页就找不回来了。咱们的 `Space` 里用 `unique_ptr` 管根，在 C++23 里用到它的移动赋值时，原来由 `first` 管的树会交给删除器处理，原来由 `next` 管的树则归 `first`。<RefLink :id="1" preview="unique_ptr 管理的对象与删除器。" /><RefLink :id="3" preview="移动赋值按 reset(r.release()) 的方式转交所管理的指针。" />

两次移动咱们都不用复制存着 `B` 的页。您看根表的页号都没换，拿到它的 `first` 还能从 `0x200000` 读出 `B`。笔者第二次看到 251，是因为新借的两页还回来了。等咱们走出花括号，`first` 把最后五页也还了，空页数才回到了 256。

## 把删除器走慢一点

请您用 `nano kernel/memory/space.cpp` 找到[建表时就放进去的 `ReleaseTree`](./02-kernel-tree.md)。如果您当时只跟着内核映射走过一次，这回咱们挑 `0x201000` 从根往下走。下面是您已经写过的代码，不用再往文件末尾添了。

```cpp
void Space::ReleaseTree::operator()(Page* table) const noexcept {
    for (const auto kEntry : table->words) {
        if ((kEntry & kValid) == 0) {
            continue;
        }
        if ((kEntry & kRead) == 0) {
            (*this)(frame(kEntry));
        } else if ((kEntry & kUser) != 0) {
            ReleasePage{}(frame(kEntry));
        }
    }
    ReleasePage{}(table);
}
```

`(*this)(frame(kEntry))` 究竟调了谁？请您回到函数名看一眼，咱们写的恰好就是 `operator()`。根表的第 0 项指向用户的中间表，所以这里又调用了同一个删除器，传进去的 `table` 换成了用户的中间表。咱们把函数调用自己的写法叫作递归。

等中间表第 0 项下面的分支处理完了，咱们还得接着查中间表的第 1 项。带着它指向的地址再进一回 `(*this)`，您就到了第二张底层表。第 0 项指向 `0x200000` 的数据，第 1 项就指向放 `rx` 的页。两项的 `R` 和 `U` 都是 1，所以咱们直接还页，绝不能拿 `rx` 的字节接着当表项解释。

请您想想为什么 `ReleasePage{}(table)` 要放在循环外面。要是把它挪到了循环前，咱们下一句 `table->words` 就要去读已经归还的页了。上回咱们专门请地址检查工具 ASan 检查的就是这样的访问。等底层表的循环走完了再还底层表，咱们回到中间表还能接着往下查。

轮到根表的第 2 项时，咱们也会递归进去。不过内核的两个叶表项都有 `R` 而没有 `U`，所以您看循环里连 `frame(kEntry)` 都没调。还记得开头的 `0x80400000` 吗？它恰好是笔者运行内核时页池的开头。假如根表就借到了头一页，您顺着内核数据映射还掉的可就是还没查完的根表呀。

::: warning 用户页将来如果要共享呢
眼下咱们每次 `map` 都借新页，所以遇到带 `U` 的叶表项就可以还掉它指向的页。可 Sv39 里的 `U` 管的是访问权限。要是您让两个用户映射指向同一页，第一棵树销毁时就会把第二棵还在用的页交回页池，咱们得另外记下还有谁在使用它。

等处理器也用上了页表，咱们得等到离开旧地址空间、让处理器缓存的旧映射失效以后才能还页。否则您把页借给了另一个程序，处理器却还可能按缓存里的旧映射去访问它。<RefLink :id="4" preview="写 satp 不会自动清除缓存的地址翻译，规范另有 SFENCE.VMA 指令。" />
:::

## 如果每次少还一页，能看出来吗

请您回到 `test/space.cpp` 的 `main` 末尾。咱们从 `0x1000` 起，每成功映射一页就把地址增加一页的大小（4096 字节），等到 `map` 失败了才停。您能算出在哪儿用完页池吗？根表和内核的中间表占了两页，用户的中间表和一张底层表又占了两页。余下的 252 页够咱们把底层表的第 1 项填到第 252 项，还远没到换表的时候。

所以咱们在 `map` 失败时要求空页数是 0。可要是每回都少还了一页，下一轮少映射一页也照样能把池子用光呀。请您看外层循环跑完三轮以后的 `Check(Pages::self().available() == memory::kPageCount)`。笔者要等最后一个 `space` 也析构了，才好问页池是不是又有 256 页可借了。

```bash
cd ~/cppos-lab/mine
cmake --build build-03 --target host_pages host_space
ctest --test-dir build-03 -R '^host\.' --output-on-failure
```

如果您查到页数只在移动赋值后不对，就核对 `Space` 里管根的成员是不是仍然写成了 `Tree root_`。如果刚执行 `reset` 就触发了 `test/poison.cpp` 里的 `Check`，咱们回去看哪条分支把同一页还了两次，尤其要看有没有误还内核叶表项指向的页。上面独立实验里第二次 `first.reset()` 操作的是空根，正常情况下用不着再调用删除器了。<RefLink :id="2" preview="unique_ptr::reset 仅在原指针非空时调用删除器。" />

Linux 这边咱们可以随时打印空页数，[下一篇回到 RV64 的 `KernelMain`](./07-software-walk.md)，咱们等两个 `Space` 都离开了作用域再查页池。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr::reset" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/reset.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::unique_ptr::operator=" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/operator%3D.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Supervisor-Level ISA · satp and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
</ReferenceCard>

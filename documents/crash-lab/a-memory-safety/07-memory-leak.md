---
title: "程序正常退出，100 个对象没人收：new 出来的内存没人释放"
description: "main 里 new 了 100 个 Node 串成链表，函数返回时没人 delete。程序正常退出码 0，-Wall 零警告，看不出泄漏。g++ 的 LeakSanitizer 一开就报 Direct 1 个加 Indirect 99 个共 1600 字节。clang++ 的 ASan 在本机不报，两家运行时不一样。LSan 只报从任何全局或栈变量都走不到的内存，全局头指针还握着的节点不算丢。治本是 unique_ptr 或者 forward_list，析构时自动释放。"
chapter: 15
order: 7
difficulty: intermediate
platform: host
reading_time_minutes: 12
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 调试
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "main 里开了个 40 MB 的数组，第一行都没跑到:栈装不下"
  - "同一块内存，我释放了两次:double free"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 程序正常退出，100 个对象没人收：new 出来的内存没人释放

## 写给谁看的

这一案咱们看的是内存泄漏里最安静的一种：main 里 new 了 100 个 Node，串成了链表，函数返回了，也没有人来 delete 它们占着的内存。程序就这么正常跑完，退出码也落在了 0、`-Wall` 也挑不出半个警告，您从外面一点都看不出内存丢过。您写过 new，也知道 new 了就得配 delete，可您未必认真想过，忘了删的时候程序会怎么样。

## 怎么走到这一步

这一案的现场就是下面这段 crash.cpp，咱们只贴了要紧的部分，文件开头的 5 行注释和一个空行省了，其余的跟您在本机看到的文件一致。配套的完整程序放在 `code/volumn_codes/crash-lab/07-memory-leak/` 里，那是三个源文件加一份 CMakeLists.txt 的小目录，您想自己动手就照着它搭。

```cpp
#include <cstdio>

struct Node {
    int v;
    Node* next;
};

int main() {
    Node* head = nullptr;
    for (int i = 1; i <= 100; ++i) head = new Node{i, head};
    std::printf("allocated 100 nodes, head->v=%d\n", head->v);
    return 0;                                             // 没人 delete
}
```

咱们不带任何 sanitizer，用 g++ 编了它，跑出来的输出就一行 `allocated 100 nodes, head->v=100`、退出码也落在了 0。换上 `-Wall -Wextra` 又编了一回，结果连一条警告都没有，编译器对那 100 个没人 delete 的节点一个字都不提。1600 字节就这么丢了，也就是到了这个节骨眼上，得请 LeakSanitizer 出场了，后面咱们就叫它 LSan。

## LSan：退出时点一遍堆上的内存

咱们前面说要请 LSan 出场，ASan 的全称是 AddressSanitizer，它是编译器自带的内存检查工具，LSan 就是它自带的泄漏检查器，装的时候不用另外做什么，咱们编译时带上 `-fsanitize=address`，它就跟着一起进来了。程序退出的时候，它就把整个堆都查过了，把已经没有指针指着的内存挑出来。咱们这回的程序是正常跑完的，可是退出前 LSan 拦了一下，报出了内存泄漏。咱们用 `g++ -std=c++17 -O0 -g -fsanitize=address -o crash_asan crash.cpp` 编出 crash_asan，跑完了之后输出里就多了这样一段：

```text
=================================================================
==1013292==ERROR: LeakSanitizer: detected memory leaks
Direct leak of 16 byte(s) in 1 object(s) allocated from:
    #0 ... in operator new(unsigned long)
    #1 ... in main crash.cpp:16
Indirect leak of 1584 byte(s) in 99 object(s) allocated from:
    #0 ... in operator new(unsigned long)
    #1 ... in main crash.cpp:16
SUMMARY: AddressSanitizer: 1600 byte(s) leaked in 100 allocation(s).
```

咱们把上面的输出一段一段看。`Direct leak` 说的是 16 字节、1 个对象，它就是链表的头节点，因为 `head` 是 `main` 的局部变量，`main` 一返回它就没了，所以头节点变得谁都够不着了。`Indirect leak` 的 1584 字节、99 个对象，则是挂在头节点后面的那一串，它们本来只有头节点的 `next` 指着，头节点丢了，它们也就跟着丢了。`SUMMARY` 把两边汇总成了 1600 字节、100 次分配的总数，咱们可以验一下这笔数：一个 `Node`（里头放的是一个 int，外加一个指下一个节点的 `next` 指针，再算上对齐补的空位）占的是 16 字节，99 乘 16 得到的是 1584，加上头节点的 16，加出来的总数就是 1600。

这两类名字咱们已经对上号了，还有一层咱们得留意：指着 Indirect 那些节点的指针，那些指针所在的节点自己也在泄漏名单里了，所以 LSan 才把两类分开列，数总数的时候就不会数乱了。分配栈咱们也顺便看一眼，`#1 ... in main crash.cpp:16` 指向的就是 `for` 循环里那句 `new Node{i, head}`，这一串节点全是从那里出来的。

咱们不开 sanitizer 的时候，程序的退出码是 0，什么也不说，开了 LSan 之后，退出码变成了 1，还多了一张清单，泄漏的名单就列在里头。

## clang++ 的 ASan 不报：两套运行时不一样

咱们把同一个 crash.cpp 交给 clang++ 也编了一遍，用的命令是 `clang++ -std=c++17 -O0 -g -fsanitize=address`，编译选项咱们一个都没改。跑起来输出的就这一行：

```text
allocated 100 nodes, head->v=100
```

跑完的退出码是 0，泄漏的事一个字没报，g++ 那边好歹还给了一张清单，咱们在这边连清单都见不着。咱们又设了 `ASAN_OPTIONS=detect_leaks=1`，把泄漏检测强制打开了，再跑出来的还是这一行，退出码也还是 0 的，可它照样什么都不说。

问题的原因出在运行时库上。LSan 是 ASan 运行时库里管泄漏检测的那部分，它可不是编译器自带的部件，咱们本机的 clang 23.1.7 链接的那套 ASan 运行时没带 LeakSanitizer 的检出，g++ 链的那套倒是带了，所以两家编译器编出来的二进制，链接的运行时库不是同一套。

这一案和前面几案不一样了。前面 12 案（memset 抹掉了虚表指针，g++ -O2 不崩而 clang 崩）和 19 案（移位越了界，g++ 得 0 而 clang 得乱数）讲的是两家编译器对未定义行为各选不同做法，本案是工具链的配置差异，您要是换台机器、换个 clang 的版本，它可能就报了。所以泄漏检测这一项，咱们认 g++ 那套，或者咱们就换 Valgrind 来测，那是一个跑的时候也查泄漏的工具，clang++ 的 ASan 就别指望它一定报了。

## probe：全局指针握着的，LSan 不算丢

probe.cpp 是咱们写的另一个程序，配套目录里放的就是它，编好了拿 `./probe head` 这样的命令跑，四个模式是靠参数挑的。crash.cpp 里 head 是局部的，咱们把它换成全局的 g_head，函数返回后它也活得好好的，然后准备了四个模式：head 一跑就把 g_head 置空，mid 一跑就把第 50 个节点从链上摘掉了，tail 一跑就把尾巴摘掉了，none 就让链保持原来的样子。咱们贴出来的是 g_head 和 main 这两部分，省掉的是文件开头，9 行注释、两个 include、struct 定义和它们后面的空行。

```cpp
Node* g_head = nullptr;                   // 全局，函数返回后还活着

int main(int argc, char** argv) {
    const char* mode = argc > 1 ? argv[1] : "none";
    for (int i = 1; i <= 100; ++i) g_head = new Node{i, g_head};
    if (std::strcmp(mode, "head") == 0) {
        g_head = nullptr;                 // 头丢了，整条链都不可达
    } else if (std::strcmp(mode, "mid") == 0) {
        Node* p = g_head;
        for (int i = 0; i < 49; ++i) p = p->next;
        p->next = p->next->next;          // 第 50 个节点从链上摘掉，没人指着它
    } else if (std::strcmp(mode, "tail") == 0) {
        Node* p = g_head;
        while (p->next->next) p = p->next;
        p->next = nullptr;                // 尾巴摘掉
    }
    std::printf("%s: done, g_head->v=%d\n", mode, g_head ? g_head->v : -1);
    return 0;
}
```

咱们跑出来的结果就列在下面的表里：

| 模式 | Direct | Indirect | 退出码 | 发生了什么 |
| --- | --- | --- | --- | --- |
| head | 16 字节 1 个对象 | 1584 字节 99 个对象 | 1 | g_head 置空了，整条链都走不到了 |
| mid | 16 字节 1 个对象 | 0 | 1 | 第 50 个节点摘掉了，链上就再没有指针指着它了 |
| tail | 16 字节 1 个对象 | 0 | 1 | 尾节点摘掉了，丢的就是它一个 |
| none | 0 | 0 | 0 | 链还好好地挂在 g_head 上，一个也没丢 |

`head` 模式丢的是整条链：Direct 的 1 个对象就是链头自己，Indirect 的 99 个就是链头牵着的其余节点，加起来正好对上 SUMMARY 里的 1600 字节 100 个对象。`mid` 模式只丢了第 50 个节点，咱们从链上摘掉的就是它，从 g_head 出发也到不了它，1 到 49 号和 51 到 100 号都还是从 g_head 走得到的，只有摘掉的第 50 个没人指。`tail` 模式的道理和 `mid` 是同一个，摘掉的只有尾节点自己。`none` 模式咱们跑下来是零泄漏，所以退出码也是 0。

LSan 的判据就一句话：只报从任何全局、静态或栈变量都走不到的内存。g_head 是全局的，函数返回了它也照样活着，从它走得到的节点就不算丢，所以 `mid` 和 `tail` 的泄漏名单上只有被摘掉的那个。crash.cpp 就不一样了，head 是局部的，整条链跟着它成了走不到的内存，所以全都算丢。这里还得看不开 sanitizer 的情况，不开它的话，咱们跑出来的四个模式退出码就全是 0。

## 修法：让析构函数去 delete

手写的链表要咱们自己管 delete，忘了就漏。咱们把链表换成标准库的 `std::forward_list`，释放的事就交给它的析构函数。

修好的 `fixed.cpp` 就这么短，开头的 4 行注释和一个空行省了，咱们贴出来看看：

```cpp
#include <cstdio>
#include <forward_list>

int main() {
    std::forward_list<int> list;
    for (int i = 1; i <= 100; ++i) list.push_front(i);
    std::printf("allocated 100 nodes, front=%d\n", list.front());
    return 0;                                             // list 析构时全部释放
}
```

咱们拿 `-fsanitize=address` 编好就跑，输出的就是 `allocated 100 nodes, front=100`，咱们一个泄漏也没看到，所以退出码也是 0。您自己也跑一跑，看到的也是同样的输出。咱们一行释放代码都没写，链表却干干净净地没了，功劳在 `forward_list` 的析构函数上：它就顺着链挨个析构节点，走到链尾就到头了，整条链占的堆内存也就都还回去了。

另一条路是 `std::unique_ptr` 链表的做法，`std::unique_ptr` 是独占一个对象的智能指针，它析构时会把管着的对象 delete 掉。咱们也来看一眼：每个 `Node` 的 `next` 也做成 `unique_ptr`，链表头析构了，整条链也就跟着析构了。咱们试了一下，10 万个节点的 `unique_ptr` 链，递归把栈打穿了，析构就崩了，所以退出码是 139。而且带环的链表咱们拿它就做不出来，环上的节点互相持有，析构根本就进不去了。`forward_list` 就不一样了，咱们也试了，100 万个节点的链正常退出了，它是迭代着释放的，也就不占栈空间了。

咱们把两条修法放到一块看，谁 new 的谁负责 delete 这个约定，还是得靠咱们自己记，一忙就漏了。RAII 的全称是资源获取即初始化，它的思路是把释放交给析构函数，编译器会在作用域结束的地方调它，该释放的自动就释放了，不用咱们惦记。

## 这一案带走了什么

这一案咱们写的时候没觉得会漏，可一百处 new 总有一处是漏的。程序跑完了，new 出来的那块内存一直没人 delete，进程活了多久它就占了多久。

程序正常退出了，不代表泄漏就没了，能靠的只有工具，编译器的差别也得算进去。您拿同一个程序在两家各跑一次，g++ 开着 ASan 报了泄漏，换成 clang++ 就不报了，两家的运行时不一样，可泄漏本身其实一点没变。

## 参考

- [operator new（cppreference）](https://en.cppreference.com/w/cpp/memory/new) 讲 new 表达式调用的分配函数，抛异常和不抛异常的版本都列在这儿了。
- [Storage duration（cppreference）](https://en.cppreference.com/w/cpp/language/storage_duration) 讲对象的存储期怎么分，new 出来的对象是动态存储期，活到 delete 才结束。
- [LeakSanitizer（Google sanitizers wiki）](https://github.com/google/sanitizers/wiki/AddressSanitizerLeakSanitizer) 讲 LSan 怎么在退出时找走不到的内存，打开和关掉它的办法也写了。

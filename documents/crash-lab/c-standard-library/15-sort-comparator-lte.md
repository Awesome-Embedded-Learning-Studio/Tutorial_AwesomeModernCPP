---
title: "排完序首元素变成 0:sort 的比较器写成了小于等于"
description: "sort 的比较器写成 a <= b，对 100 个相等的元素排序。严格弱序要求 comp(a,a) 为 false，<= 违反了。不开 ASAN 退出码 0，首元素变成 0，悄悄错排序。开 ASAN 报 heap-buffer-overflow，栈顶是 __unguarded_partition。-O2 和 -O0 报的一样。元素全不同时 bug 藏着，<= 和 < 等价。元素不超过 16 个只走插入排序，越不了界。-D_GLIBCXX_DEBUG 比 ASAN 更早拦下，第一次比较前就 assert。"
chapter: 15
order: 15
difficulty: intermediate
platform: host
reading_time_minutes: 14
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 容器
  - 调试
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "循环还没走完，脚下的数组换了地方:范围 for 里 push_back"
  - "一个没人管的线程，把整个进程带走了:std::thread 忘了 join"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 排完序首元素变成 0:sort 的比较器写成了小于等于

## 写给谁看的

这一案咱们看的是比较器里多写的一个等号。您多半写过 sort 的比较器，八成也把条件顺手写成了 `a <= b`，觉得它跟 `a < b` 是差不多的。元素全不同的时候，两种写法排出来的结果确实一样，咱们平时也都是这么写的。可 sort 对比较器的要求叫严格弱序，`<=` 对相等的元素偏偏返回 true，约定到这里就破了，后面的毛病全是从这儿来的。

您喂的元素像不像，划出了崩与不崩的分界。元素全不同了，`<=` 和 `<` 算出来的结果一样，bug 也就一直触发不了。相等元素攒到了一百个，libstdc++ 的分区函数 `__unguarded_partition` 会把迭代器推过数组边界，咱们以为一切都在自己的一百个数里头，实际的读取已经越过了边界。libstdc++ 是 g++ 自带的标准库实现，clang++ 默认用的也是它，libc++ 则是 LLVM 那边的另一套标准库，咱们后面还会碰见它。不开 ASAN 的话，程序一声不吭地就跑完了，退出码给的是 0，排序的结果却悄悄错了。ASAN 是个帮您看着内存的检查器，您手边只要装着 g++，就能拿 `-fsanitize=address` 把它开起来了，一开就看见了越界。

## 怎么走到这一步

出事的代码短得可以整个贴在下面，咱们一行一行看。您要是手痒，把这几行敲进自己的电脑也行。

```cpp
#include <algorithm>
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> v(100, 7);
    std::sort(v.begin(), v.end(), [](int a, int b) { return a <= b; });
    std::printf("first=%d size=%zu\n", v.front(), v.size());
    return 0;
}
```

源文件的开头还有 6 行注释，上面贴出来的代码没带它们，咱们后文引的 `crash.cpp:14` 数的是源文件里的行号。

咱们把它存成 `crash.cpp`，配套的代码全在 `code/volumn_codes/crash-lab/15-sort-comparator-lte/` 里头。除了出事的这个文件，还有改好了的 `fixed.cpp` 和做探测用的 `probe.cpp`。您顺手把它们也取下来，后头对着看就方便了。

咱们不开 ASAN，就地编了跑一遍。只要您用的也是 libstdc++，多半就是这个样子了。

```bash
$ g++ -std=c++17 -O0 -g crash.cpp -o crash
$ ./crash
first=0 size=100
$ echo $?
0
```

vector 的 size 还是 100，首元素却成了 0。sort 平平稳稳地跑完了，可结果就是错了。您喂进去的是一百个 7，排完了，最小的本该还是 7，0 是哪儿冒出来的，咱们的代码里可从来没有写过 0。

真正的麻烦是它不出声。崩了的错您马上就能抓到，悄悄错掉的却一路带着错往前走，交到您手里的退出码还是 0。您回头找病根的时候，多半不会想到去查一个跑得平平安安的程序。


## 开了 ASAN 才看见

不开 ASAN 的话，它只是悄悄把顺序排错了，开了就能看见越界。咱们换上 ASAN（`g++ -std=c++17 -O0 -g -fsanitize=address`）再编一遍跑起来，越界读当场就被逮住了，进程也就跟着停了，退出的码是 1，报出来的错是这样的。

```text
=================================================================
==293063==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x794f83de01d0 at pc 0x5cf8a84dc292 bp 0x7ffd6b8df7f0 sp 0x7ffd6b8df7e0
READ of size 4 at 0x794f83de01d0 thread T0
    #0 0x5cf8a84dc291 in __unguarded_partition<__gnu_cxx::__normal_iterator<int*, std::vector<int> >, main()::<lambda(int, int)> > /usr/include/c++/16/bits/stl_algo.h:1839
    #1 0x5cf8a84da732 in __unguarded_partition_pivot<__gnu_cxx::__normal_iterator<int*, std::vector<int> >, main()::<lambda(int, int)> > /usr/include/c++/16/bits/stl_algo.h:1865
    #2 0x5cf8a84d9a65 in __introsort_loop<__gnu_cxx::__normal_iterator<int*, std::vector<int> >, long int, main()::<lambda(int, int)> > /usr/include/c++/16/bits/stl_algo.h:1897
    #3 0x5cf8a84d9896 in __sort<__gnu_cxx::__normal_iterator<int*, std::vector<int> >, main()::<lambda(int, int)> > /usr/include/c++/16/bits/stl_algo.h:1913
    #4 0x5cf8a84d965d in sort<__gnu_cxx::__normal_iterator<int*, std::vector<int> >, main()::<lambda(int, int)> > /usr/include/c++/16/bits/stl_algo.h:4849
    #5 0x5cf8a84d9419 in main crash.cpp:14
    #6 0x7c0f84c27780  (/usr/lib/libc.so.6+0x27780)
    #7 0x7c0f84c278b8 in __libc_start_main (/usr/lib/libc.so.6+0x278b8)
    #8 0x5cf8a84d91d4 in _start (crash-asan+0x21d4)

0x794f83de01d0 is located 0 bytes after 400-byte region [0x794f83de0040,0x794f83de01d0)

SUMMARY: AddressSanitizer: heap-buffer-overflow crash.cpp:14 in main
```

地址和进程号每回跑都会换一批新的，您屏幕里贴出来的数对不上也不用奇怪。贴出来的输出是删减过的，路径里的构建目录前缀咱们缩掉了，vector 构造时的分配栈那一段（`allocated by thread T0 here:` 领头的几行）也截了，越界地址后头的 shadow bytes 表格、它附带的图例和结尾的 ABORTING 一行也都删了，各帧末尾的 `(BuildId: ...)` 后缀同样抹掉了。这几样咱们都没贴进去，您自己跑的时候屏幕上会看到它们，其余的输出跟原样一致。

咱们对着 `0 bytes after 400-byte region` 数一数，vector 里装了 100 个 int，一个 int 也就占了 4 个字节，100 个凑起来就满 400 个字节了，所以越界读到的地方恰好压在数组尾后的头一个字节上。READ of size 4 告诉您它一口气读了 4 个字节，可那块内存早就出了 vector 的边界。

栈顶的 `__unguarded_partition` 是 libstdc++ 排序流程里的内部一步，干的活就在 bits/stl_algo.h 的 1839 行。它从区间的两端往中间走，每走一步就找咱们写的比较器问一次该不该停，严格弱序保证了它走到边界前就停得下来。严格弱序的要求并不玄，相等的元素就不算更小，比较器只在左边真的更小时才许答 true。可您给的 `<=` 碰上相等元素照样返回 true，分区函数就以为还没到该停下的地方，于是一路冲出了数组的尾巴。咱们顺着栈往下找到 #5，`main crash.cpp:14` 就是您代码里 sort 的那一行，过错确实出在咱们自己写的比较器上。

您或许会担心 `-O2` 把报错抹掉，咱们把同一份代码加上 `-O2` 又编了一遍，报的还是同一处越界，栈上的函数名和行号与 `-O0` 的一模一样，只是帧的地址合并成了两组，头三帧（#0 到 #2）并成了同一个地址，后三帧（#3 到 #5）并成了另一个地址，退出的码照样是 1，可见优化掩盖不了它。

clang++ 那边咱们也在自己的机器上验过了，23.1.7 开着 ASAN 报的是同样的 heap-buffer-overflow，栈顶也还是原来的 `__unguarded_partition`，因为 clang 默认用的标准库就是 libstdc++。咱们又试着加 `-stdlib=libc++` 换标准库，结果编译直接失败了，报的是 `fatal error: 'algorithm' file not found`，咱们的机器上压根就没装 libc++。

## probe：什么时候崩、什么时候藏着

咱们写了 probe 这个小程序，把相等程度当成了变量，mode 是命令行的第二个参数，咱们在 equal、two、distinct 三个值里挑一个传给 probe，每个 mode 改的也只是这个程度，比较器还是那个写错的 `<=`，lambda 的本体就下面这一行：

```cpp
auto bad = [](int a, int b) { return a <= b; };
```

| mode | 退出码 | 发生了什么 |
| --- | --- | --- |
| `equal` | 0 | 100 个相等的 7，first=0，排序悄悄错了 |
| `two` | 139 | 0 和 1 交替的输入，直接就段错误了 |
| `distinct` | 0 | 0 到 99 各出现了一次，first=0，结果倒是对的 |

三个 mode 的结局摆在一起，看到的就是三层。全相等的时候最不容易察觉，排序早就错了，程序还没有一点报错的动静。两种值的时候崩得最响，比较器把相等也当成了严格小于，越界反而走得更远，直接就段错误了。全不同的时候 bug 就藏起来了，输入里找不出相等的元素，`<=` 和 `<` 也就等价了，所以排序照旧做对，first 也就是咱们想要的 0。

头一层的错法就是把一个来历不明的值塞进了首元素，咱们碰上的就是程序不崩、结果错了也没人知道。

咱们又把元素的个数换了，`./probe 3 equal` 和 `./probe 2 equal` 都返回了 first=7，退出码也稳稳地停在 0，程序跑得好好的。原因咱们得去 libstdc++ 的 sort 源码里找，sort 的实现对不超过 16 个元素的区间只走插入排序（`__insertion_sort`），而 `__unguarded_partition` 是快排分区才调的函数，小区间根本就没走到那儿的机会，也就越不了界。阈值 16 也不是咱们随手挑的数，它是 libstdc++ 在 stl_algo.h 里写死的 `_S_threshold = 16`，`__introsort_loop` 就是按它把小区间留给插入排序的。同一个 bug 碰上不同的数据量，数据少了它就不触发，数据多了它才炸，这也是它难查的又一个原因。您想复现它，就得把元素个数放大了再看。

`./probe 100 equal` 这一回咱们开着 ASAN 再跑，它也照样报了 heap-buffer-overflow，退出码也给的是 1，和主程序的表现完全一样。


## 编译器为什么没拦，_GLIBCXX_DEBUG 能拦

g++ 16.2.1 和 clang 23.1.7 编译 crash.cpp 的时候给的都是零警告，您可别因为这样就放心了，其实比较器写的是 `<=`，它合不合法得按严格弱序的要求来判，而这套要求是运行时才兑现的东西，编译器在编译期是看不出来的，得等排序真的跑起来、比较函数被调用了，违反了您才看得见。

您想当场把它抓住，办法是现成的，编译的时候咱们把 `-D_GLIBCXX_DEBUG` 这个宏加上，libstdc++ 就会换成带检查的版本，sort 在第一次比较之前就 assert 掉了，进程也就直接 abort 了，退出码也就落到了 134，输出是这样的：

```text
/usr/include/c++/16/bits/stl_algo.h:4847:
In function:
    void std::sort(_RAIter, _RAIter, _Compare) [with _RAIter =
    gnu_debug::_Safe_iterator<gnu_cxx::normal_iterator<int*, vector<int,
    allocator<int> > >, debug::vector<int>, random_access_iterator_tag>;
    _Compare = main()::<lambda(int, int)>]

Error: comparison doesn't meet irreflexive requirements, assert(!(a < a)).

Objects involved in the operation:
    instance "functor" @ 0x7ffc65ab6d3f {
      type = main::{lambda(int, int)#1};
    }
    iterator::value_type "ordered type"  {
      type = int;
    }
```

它检查的是 `!(comp(a,a))`，也就是咱们拿元素自己跟自己比了一遍，得到的结果必须是 false，而 `<=` 恰好就在这里翻了车，相等的元素一进来，`comp(a,a)` 就返回了 true，非自反的要求就这么被咱们违反了，assert 就立刻把程序拦下来了。而它比 ASAN 报得早，ASAN 得等越界读真的发生了才响，这个检查在第一次比较就把程序拦住了，破坏还来不及发生的时候，程序就已经停了。

代价您也得心里有数，咱们把宏一加上去，整个标准库就都换成带检查的实现了，运行速度也就明显掉下来了，所以它只适合调试的时候开，您可千万别把它带进正式构建里。

## 修法：改成 <

修法一句话就够了，咱们把比较器里的判断改成 `return a < b;`，您照着写就是：

```cpp
return a < b;
```

改完咱们再跑一遍，咱们看到的输出是 `first=7 size=100`，退出码也回到了 0，程序安安稳稳跑到底了。

`<` 为什么就是对的呢？咱们回到严格弱序的要求上看，非自反的要求，`_GLIBCXX_DEBUG` 一节的 assert 已经验过了，而 `<` 天生就满足它，元素自己跟自己比永远比不出更小的结果，相等元素进来的时候比较器返回 false，sort 也就知道该停了，也不会再围着相等的元素打转，越界自然就无从发生了。剩下的两条要求 `<` 也全都满足，非对称说的是比出了 `a < b` 就不许再有 `b < a`，传递性说的是 `a < b`、`b < c` 都成立的时候 `a < c` 也得跟着成立，所以它是合格的严格弱序比较器。

## 这一案带走了什么

咱们写这段代码的时候，想要的不过是排个序。手边顺手的工具是 `<=`，它和 `<` 差了一个等号，它俩在多数数据上给出的结果一个样，只有相等元素才会让咱们看出两者的不同。sort 自己可不知道什么时候该停，它把这个判断交给了比较器，可 `<=` 对相等元素返回的是 true，sort 就把这对元素当成了已经有序，分区也就跟着走过了头。

它藏了多深，probe 一节看到的三层已经摆在了您眼前。所以您把比较器改回 `<` 之后，复查的时候给编译命令加上 `-D_GLIBCXX_DEBUG`，让检查版替您再验一遍。

## 参考

- [std::sort（cppreference）](https://en.cppreference.com/w/cpp/algorithm/sort)，它列了 sort 的用法与复杂度，也写明了 comp 得满足 Compare 的要求。
- [Compare（cppreference 的 Named Requirements 页面）](https://en.cppreference.com/w/cpp/named_req/Compare)，它把严格弱序的要求逐条摆了出来，非自反、非对称、传递性这三条也全都写在里面。
- [alg.sorting（C++ 标准草案）](https://eel.is/c++draft/alg.sorting)，它是标准草案的条文，排序这一章对比较器的约束就写在这里面。
- [stl_algo.h（libstdc++，GitHub 镜像）](https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/stl_algo.h)，GCC 里 sort 的实现就装在这个头文件中，您可以顺着它看到分区循环是怎么停下来的。

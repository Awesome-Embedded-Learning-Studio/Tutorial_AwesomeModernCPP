---
title: "循环还没走完，脚下的数组换了地方:范围 for 里 push_back"
description: "范围 for 在循环开始之前就存下了 begin 和 end。循环体里的 push_back 一旦引起扩容，旧缓冲区被释放，循环变量的引用和那两个迭代器全部悬垂。Linux 下进程不崩，退出码 0，第二、三轮读到的是 tcache 留在旧缓冲区里的字节，一个是 5 或 6，一个是每次都变、正负不定的怪数，新追加的元素也没有被循环访问。提前预留容量时不读垃圾，可循环同样只走原来的轮数。ASAN 报 heap-use-after-free，-D_GLIBCXX_DEBUG 报 attempt to increment a singular iterator，g++ 与 clang++ 的常规警告都不报。治本是循环体里不碰正在遍历的容器。"
chapter: 15
order: 13
difficulty: intermediate
platform: host
reading_time_minutes: 12
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - vector
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "同一块内存，我释放了两次:double free"
  - "悬垂指针:释放之后,指针还活着"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 循环还没走完，脚下的数组换了地方:范围 for 里 push_back

这一案写给写过范围 for 的您，您也许在循环体里给正在遍历的 `std::vector` 追加过元素。您手边有 g++ 或者 clang++，有 GDB 的话可以跟着看旧缓冲区里剩下的是什么。读完这篇您就能说出它为什么不崩却读到了奇怪的数，也知道预留容量之后为什么还是错的。

## 把它造出来

咱们给 `vector` 放三个元素，容量也正好是三个元素的大小，然后在范围 for 里追加了一个 `4`。配套代码放在了 `code/volumn_codes/crash-lab/13-push-back-in-range-for/`，`grow` 模式演的就是这段:

```cpp
std::vector<int> v{1, 2, 3};  // size 和 capacity 都是 3,再来一个就要扩容
for (auto& x : v) {
    ++round;
    std::printf("round %d: &x = %p, x = %d (size=%zu capacity=%zu data=%p)\n", round,
                static_cast<void*>(&x), x, v.size(), v.capacity(),
                static_cast<void*>(v.data()));
    if (x == 1) {
        v.push_back(4);  // 扩容:旧缓冲区释放,x 和循环里存下的 end 都悬垂
    }
}
```

片段里咱们省去了 `run_grow` 这个函数的外壳，还有循环前面的两行打印，以及给 `round` 归零的那一行。

```text
before: size=3 capacity=3 data=0x597140d5f020
round 1: &x = 0x597140d5f020, x = 1 (size=3 capacity=3 data=0x597140d5f020)
round 2: &x = 0x597140d5f024, x = 5 (size=4 capacity=6 data=0x597140d5f040)
round 3: &x = 0x597140d5f028, x = 755815725 (size=4 capacity=6 data=0x597140d5f040)
after: size=4, elements are 1 2 3 4
```

您看第二轮和第三轮。按理 `x` 该是 2 和 3 的，咱们读到的却是 5 和 755815725，拿到的退出码仍然是 0。咱们连跑了八次，八次都活得好好的，咱们逐次记下了每一轮读到的数:第二轮读到的不是 5 就是 6，第三轮读到的是一串每次都不一样、正负不定的怪数，八次里五次是正的、三次是负的。最后那行 `after` 倒是四个元素都对，因为它是循环之后另起的一次遍历。

## 两个迭代器在循环开始前就定下了

范围 for 的写法看着只有一层，标准在 `[stmt.ranged]` 里给了它的等价形式:循环体外面已经存下了 `begin` 和 `end` 两个迭代器，之后的比较和递增用的都是它们，整个循环期间也不再重新取了。咱们这一轮的 `push_back` 让容量从 3 变成了 6，`vector` 搬了新家，旧缓冲区还给了堆，变成了一块谁都可以拿走的空闲内存。`begin` 当时正指着旧缓冲区的第二个元素，循环变量 `x` 就是它的引用，`end` 也还停在旧缓冲区的末尾。

咱们让 GDB 在第二轮停下，下面 `_M_impl._M_start` 是 libstdc++ 里 `vector` 存数据区起点的那个成员，`$old` 是咱们定义的一个便利变量，装的是旧缓冲区的起点。这段是用 GDB 命令文件跑的，每一行开头带 `+` 的是命令本身，紧跟着的是它的回显，其中 `x/4gx` 是让 GDB 按十六进制显示 4 个 8 字节的值:

```text
+p &x
$1 = (int *) 0x55555556c024
+set $old = (unsigned long)&x - 4
+x/4gx $old
0x55555556c020:	0x000000055555556c	0x3df07cf7ff91bfa3
0x55555556c030:	0x0000000000000000	0x0000000000000021
+p v._M_impl._M_start
$2 = (std::_Vector_base<int, std::allocator<int> >::pointer) 0x55555556c040
```

`x` 的地址 `0x55555556c024` 在旧缓冲区里，`vector` 的数据已经搬到了 `0x55555556c040`。旧缓冲区从 `0x55555556c020` 起的 12 个字节，开头的那 8 个字节现在是 `0x000000055555556c`，后面的 8 个字节是 `0x3df07cf7ff91bfa3`，这两组数您在 [double free 那一案](../a-memory-safety/04-double-free.md)里认过:被释放的小块进了 tcache，也就是 glibc 给每个线程留的空闲块缓存，新还回来的块挂在链表头，开头的那 8 个字节是和块地址异或过的下一个空闲块指针，后面的 8 个字节是随机记号。这里的链表当时是空的，异或出来剩下的正好是旧地址右移 12 位的 `0x55555556c`。

咱们读到的数也就是从这两组字节里来的。旧缓冲区是整块被释放的，开头的那 8 个字节盖住了原来的元素 1 和元素 2，元素 2 占的是它的高 4 个字节，换算出来的整数也就是 5 了，所以第二轮读到的是 5。堆的地址每次运行都不同，右移 12 位之后高 4 个字节的值也就只在 5 和 6 之间变，第二轮读到的也就在这两者之间变。元素 3 的位置落在记号的低 4 个字节上，所以第三轮读到的是一串每次都不一样的怪数，记号是随机的 64 位数，低 32 位落进 `int` 的时候正负各半，咱们上面八次里三次是负数就是这个缘故。

## 循环还少走了一轮

`end` 也是旧的，它指着旧缓冲区里原来第三个元素之后的位置。`begin` 递增到那里的时候循环就结束了，所以循环只走完了旧的那三轮，新追加的元素 `4` 根本没有被循环看到。`after` 那一行里能看到的是四个元素，是因为它另起了一次遍历。这个案子干的其实是两件更安静的事:让咱们读了两个已经不属于咱们的整数，又让咱们漏掉了一个本该处理的元素。

## 预留够容量，读不到垃圾，可还是错的

咱们用 `roomy` 模式在循环之前做了一步 `reserve(10)`，后面的 `push_back` 不扩容:

```text
before: size=3 capacity=10 data=0x61ca82fec040
round 1: &x = 0x61ca82fec040, x = 1 (size=3)
round 2: &x = 0x61ca82fec044, x = 2 (size=4)
round 3: &x = 0x61ca82fec048, x = 3 (size=4)
after: size=4, elements are 1 2 3 4
```

这一回读到的都是原值，ASAN 和 libstdc++ 的调试模式也都没有报，可循环照样只走完了旧的那三轮。ASAN 是消毒器里常用的一种，编译的时候加上的是 `-fsanitize=address`，程序访问了不该访问的内存时它会当场报错。咱们看标准在 `[vector.modifiers]` 里写的是很清楚的，没有发生重分配的时候，插入点之前的迭代器和引用都还有效，但从插入点往后的都失效了，末尾的那个 `end` 也算在失效的里面。所以这样的写法同样是未定义行为，只是实现上拿一个已经失效的迭代器，也就是旧的 `end`，去和还有效的 `begin` 比大小没出乱子，漏掉的那个元素才是它真正的后果。

| 模式 | 扩容了吗 | 退出码 | 读到的 | 新元素被访问了吗 |
|---|---|---|---|---|
| `grow` | 扩了，容量 3 变 6 | 0 | 第二、三轮读到 tcache 留下的字节 | 没有 |
| `roomy` | 没扩 | 0 | 都是原值 | 没有 |
| `index` | 扩了 | 0 | 四个都是原值 | 访问到了 |

## 按下标遍历的对照

咱们用 `index` 模式把循环换成 `for (std::size_t i = 0; i < v.size(); ++i)`，每一轮都重新读的是 `size()`，新追加的元素自然就在遍历范围里了:

```text
index 0: v[i] = 1
index 1: v[i] = 2
index 2: v[i] = 3
index 3: v[i] = 4
after: size=4, elements are 1 2 3 4
```

## ASAN 和调试模式各管一段

咱们开 ASAN 跑 `grow`，报告指名道姓地说是 `crash.cpp` 第 21 行，也就是循环体里读 `x` 的那一行，读了一块已经释放的 12 字节区域，释放它的是 25 行的 `push_back`，中间隔着的是 `_M_realloc_append`，那是 libstdc++ 里 `vector` 扩容时搬元素的内部函数。下面贴的报告咱们删过两处:一处是把长路径缩成了 `.../13-push-back-in-range-for/` 和 `.../bits/`，另一处是只留和本案有关的帧，所以栈帧的编号是不连续的，`#0`、`#5`、`#7`、`#8` 都是报告原来的编号。读栈 `#0` 之后的 `main` 与系统帧咱们截去了，释放栈 `#5` 之前 `operator delete` 和 `deallocate` 那五帧、`#5` 与 `#7` 之间的 `emplace_back` 帧、`#8` 之后的 `main` 与系统帧咱们也都截去了，末尾整段记录分配位置的 `previously allocated` 同样没有贴，保留下来的行号是原样的:

```text
==161==ERROR: AddressSanitizer: heap-use-after-free on address 0x79d04abe0014 at pc 0x632b08d0d591 bp 0x7ffe2ec73af0 sp 0x7ffe2ec73ae0
READ of size 4 at 0x79d04abe0014 thread T0
    #0 0x632b08d0d590 in run_grow .../13-push-back-in-range-for/crash.cpp:21

0x79d04abe0014 is located 4 bytes inside of 12-byte region [0x79d04abe0010,0x79d04abe001c)
freed by thread T0 here:
    #5 0x632b08d100c0 in void std::vector<int, std::allocator<int> >::_M_realloc_append<int>(int&&) .../bits/vector.tcc:649
    #7 0x632b08d0f106 in std::vector<int, std::allocator<int> >::push_back(int&&) .../bits/stl_vector.h:1424
    #8 0x632b08d0d677 in run_grow .../13-push-back-in-range-for/crash.cpp:25
```

libstdc++ 自带的还有一套调试模式，咱们在编译的时候加上的是 `-D_GLIBCXX_DEBUG`，容器换成了会盯着迭代器的版本，`grow` 模式在第二轮递增 `begin` 的时候就被按住了，拿到的退出码是 134。下面咱们只贴报告里要紧的两行，中间那段说明是哪个 `operator++` 的模板信息和列出迭代器状态的 `Objects involved` 段，咱们都略去了:

```text
/usr/include/c++/16/debug/safe_iterator.h:392:
Error: attempt to increment a singular iterator.
```

调试模式在 `roomy` 模式面前就没辙了，那里的迭代器并没有变成它眼里的无效状态，漏掉的元素它也就看不见了。咱们把 `crash.cpp` 交给 g++ 和 clang++，`-Wall -Wextra` 都是开着的，两家给的都是零条警告，clang-tidy 的 `bugprone` 一组也是零条。这一案能靠的只有 ASAN 和调试模式，而调试模式还只管扩容的那一半。

## Windows 那一半还没有记录

这一案的 Windows 结局还没有实测记录。MSVC 的调试迭代器 `_ITERATOR_DEBUG_LEVEL` 在这一案里怎么表现，笔者没在 MSVC 上验证过，这里也就不贴输出了。

## 治本:循环体里不碰正在遍历的容器

稳妥的做法只有一条，您在循环体里对正在遍历的容器只读不写，想追加的元素您另外攒着，等循环结束了再一起放进去。配套的 `fixed.cpp` 的头一种写法就是这样的，第二种是换成每轮重新读 `size()` 的下标循环，前提是您想清楚了新元素这一轮要不要访问。

```cpp
// 修法一:先收集,循环结束再追加
std::vector<int> v{1, 2, 3};
std::vector<int> to_append;
for (auto x : v) {
    if (x == 1) to_append.push_back(4);
}
v.insert(v.end(), to_append.begin(), to_append.end());

// 修法二:按下标遍历,每轮重新读 size(),想访问新加的元素就让它自然发生
for (std::size_t i = 0; i < v.size(); ++i) {
    if (v[i] == 1) v.push_back(4);
}
```

片段里咱们省去了两个函数的外壳、修法二开头的 `std::vector<int> v{1, 2, 3};` 和各自末尾三行打印。

```text
fix 1: size=4, elements are 1 2 3 4
fix 2: size=4, elements are 1 2 3 4
every element visited exactly as intended
```

两种修法跑出来的四个元素都对。下标循环的代价是您得接受新元素也被访问，如果追加的条件会让它再追加，循环也就停不下来了，那样的场合用头一种更稳。

配套代码放在了 `code/volumn_codes/crash-lab/13-push-back-in-range-for/`，构建出来的 `crash` 接受一个命令行参数选模式，不带参数的时候跑的是 `grow`，您构建好以后把 `./crash grow`、`./crash roomy`、`./crash index` 三种各跑一遍。[下一案](14-thread-forgot-join.md)咱们离开容器，看一个连编译器都要替您着急的疏忽:建好的 `std::thread` 您忘了 `join`，析构函数跑的时候，进程也就直接 abort 了。

## 参考

- [C++ 标准草案的 `[stmt.ranged]`](https://eel.is/c++draft/stmt.ranged)
- [C++ 标准草案的 `[vector.modifiers]`](https://eel.is/c++draft/vector.modifiers)
- [libstdc++ Debug Mode](https://gcc.gnu.org/onlinedocs/libstdc++/manual/debug_mode.html)

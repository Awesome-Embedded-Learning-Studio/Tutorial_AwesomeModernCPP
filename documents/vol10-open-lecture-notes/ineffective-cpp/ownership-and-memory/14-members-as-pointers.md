---
title: "把成员都改成指针，对象小了复制却贵了八倍"
description: "想让对象小一点，于是把每个成员都改成指针 new 在堆上。sizeof 从 72 缩到 24，可复制一次要三次堆分配加三次拷贝，比直接存值慢 8 到 10 倍。访问倒是没差，-O2 下编译器把读取提出循环，省掉了间接。小对象直接存值，真要缩小 sizeof 用 pimpl 把所有指针收成一个。"
chapter: 16
order: 14
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "到处用 shared_ptr，可没人真的共享所有权:按值传参的引用计数"
cpp_standard: [14, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把成员都改成指针，对象小了复制却贵了八倍

这一篇是 Ineffective C++ 的第十四案，也是所有权与内存这一组的第二篇。写过几行 C++ 类的您可能也这么干过：为了让对象小一点，您听说一个指针只占 8 个字节，就把成员全换成了指针，省下的字节看起来是白捡的。这一案就拿实测把这么换的代价数出来，看看对象小了以后，复制那一头付出了什么。

## 一段看起来很合理的指针化

咱们要看的这段代码不长，摆的是同一个对象的两种存法：一种就把两个 string 加一个 int 直接存在对象里，按本机的布局要占 72 个字节，另一种就全换成三个指针了，之后就只剩 24 个字节了，光看数字确实挺划算的。完整的 `ineffective.cpp` 就贴在下面，咱们从 `#include` 那一行起贴，文件头上那十行注释省了，其余的一字没动。

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

struct ByValue {
    std::string a = "hello", b = "world";
    int n = 42;
};

struct ByPointer {
    std::string* a;
    std::string* b;
    int* n;
    ByPointer() : a(new std::string("hello")), b(new std::string("world")), n(new int(42)) {}
    ByPointer(const ByPointer& o)
        : a(new std::string(*o.a)), b(new std::string(*o.b)), n(new int(*o.n)) {}
    ~ByPointer() { delete a; delete b; delete n; }
};

int main(int argc, char** argv) {
    constexpr int N = 1000000;
    int k = argc > 1 ? std::atoi(argv[1]) : 1;
    ByValue v0; v0.n = k;
    ByPointer p0; *p0.n = k;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) { ByValue v = v0; (void)v; }
    auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) { ByPointer p = p0; (void)p; }
    auto t2 = std::chrono::steady_clock::now();
    std::printf("copy x%d: by value %lld us, by pointer %lld us\n", N,
        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count()));

    volatile long long sink = 0;                        // volatile 防编译器折叠循环
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N * 10; ++i) sink += v0.n;
    t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < N * 10; ++i) sink += *p0.n;
    t2 = std::chrono::steady_clock::now();
    std::printf("access x%d: by value %lld us, by pointer %lld us\n", N * 10,
        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count()));

    std::printf("sizeof: by value %zu, by pointer %zu\n", sizeof(ByValue), sizeof(ByPointer));
    std::printf("sink=%lld\n", static_cast<long long>(sink));
    return 0;
}
```

这个例子的配套代码放在 `code/volumn_codes/ineffective-cpp/14-members-as-pointers/` 里，您拿 g++ 加 -O2（-O2 是开优化的档位，-O0 是不开优化的档位）编译就能复现，咱们跑了三遍，命令行参数给的是 7。复制这一项的差距最扎眼，by value 三次跑出了 2869、3016、2894 微秒，可 by pointer 那边的三次就是 23842、23781、23557 微秒，差不多就到 8 倍了。这一手是把成本挪到了复制上，省下来的 48 个字节就这么变成了多花的时间。

## 复制贵在哪：三次 new 加三次拷贝

咱们数分配的办法其实很直接，把两个写法都在 /tmp 下编译了一遍，也重载了 operator new，把每一次堆分配都数了。ByValue 的复制一次堆分配都没有，因为 hello 和 world 这样的初值都短，走了 SSO，字符就装在对象内部的缓冲区里，也就没碰堆了。ByPointer 的复制一次就要三次了，a、b、n 各自 new 了一次，每次复制做的就是三次 new、三次拷贝和三次 delete。

这儿的计数代码就是下面几行，`operator new` 是 new 背后真正申请内存的函数，咱们重载它，让它每次申请内存的时候都把计数器加一，所以数出来的就是堆分配的回数：

```cpp
static long g_allocs = 0;

void* operator new(std::size_t sz) {
    ++g_allocs;
    if (void* p = std::malloc(sz)) return p;
    throw std::bad_alloc{};
}
```

换了 clang++ -O2 再复测，ByValue 的复制一次是 2250、2310、2274，ByPointer 就到了 24072、24034、23341，差距比 g++ 跑出来的还要更大一点，访问的耗时也照旧持平。咱们又退回 g++ -O0 看了看，ByValue 的复制升到了 51249，ByPointer 也升到了 59826，差距就缩到了 1.2 倍，因为没优化的时候 string 的复制本身就贵，三次 new 就没那么显眼了。

## 访问为什么没差：编译器把读取提出了循环

咱们把两边访问循环的汇编都抓了出来，您看下面这两段（g++ -O2 -S 的输出）。读 n 的时候，ByValue 的路径就一条 movslq，直接从栈帧的偏移里拿：

```text
	movslq	144(%rsp), %rdx
```

这行的意思咱们说清楚，`movslq` 是把 32 位整数装进 64 位寄存器的指令，`144(%rsp)` 是从栈上偏移 144 字节的地方读，也就是 v0 的 n 在 main 栈帧里的位置。

ByPointer 的路径就要两条 mov 了，咱们接着往下看：

```text
	movq	16(%rsp), %rax
	movslq	(%rax), %rcx
```

头一条读的是指针，后一条解了引用才拿到 n。可咱们看到两条路径的 mov 都让 GCC 提到了循环外面，循环体里就只剩对 volatile sink 的 addq，加上计数的 subl 和 jne 了（结果写进一个编译器不敢删的落点，免得循环被整个优化没了）。两边读 n 的耗时差不多，靠的就是循环不变量提升，编译器发现一个值在循环里是不变的，就把它搬到了循环外只算一次，解引用的那一次间接也就不用再花代价了。

当然，这个持平是有前提的。要是咱们在循环里也改了 n，而且改的办法编译器看不透，比如改动是经函数指针做的，那每一次读取就都得真的解引用了，间接的代价才显出来。这个变体咱们没有实测，写出来只是说明把读取提出循环这个优化的前提。

## 修法：小对象存值，大对象 pimpl

成员的大小有大也有小，所以咱们可以按大小来挑存法。小的时候就直接存值，让编译器把短字符串塞进 SSO 的就地缓冲里，大了才换成 pimpl，把实现挪进堆上的 Impl 结构里。您看修好的版本，要紧的部分就这么几行。

```cpp
struct Impl {
    std::string a = "hello", b = "world";
    int n = 42;
};

struct Pimpl {
    std::unique_ptr<Impl> impl = std::make_unique<Impl>();
    Pimpl() = default;
    Pimpl(const Pimpl& o) : impl(std::make_unique<Impl>(*o.impl)) {}
    Pimpl& operator=(const Pimpl& o) { impl = std::make_unique<Impl>(*o.impl); return *this; }
    int n() const { return impl->n; }
};
```

咱们把修好的版本跑了一遍，复制的耗时是 12129 微秒，sizeof 也掉到了 8 个字节。这个成绩其实正好卡在了中间。跟 ByPointer 的 23800 微秒比，它快了一半，因为 pimpl 的复制构造只 new 一次，而 ByPointer 得把三份成员各拷一遍，堆分配少了两次。可它还是比 ByValue 的 2900 微秒慢了 4 倍，因为 pimpl 的每次复制都得给新的 Impl 做一次堆分配，而 ByValue 的复制就是整个对象在栈上一次拷完，一次堆分配都省了。

cppreference 在 pimpl 的页面里其实说得很直白，这个手法就是把实现的细节藏进一个单独的类里，外面的代码就靠一根不透明的指针去访问，不透明是说这根指针指向的类型只有声明没有定义，外面的代码只知道有这么个指针，不知道里面装的是什么。讲运行时开销的一段把代价列得更细，咱们每调用一次私有成员函数，就多一层经指针的间接，函数体里访问公有成员的时候又要再经一层，两层间接都跨了编译单元（编译单元就是一个 .cpp 文件加上它 include 的东西，一次编译的对象就是它），只有开了链接期优化（LTO）才消得掉，LTO 是编译器在链接的时候跨文件看代码，把能内联的内联掉，对象还可能因为多出来的那根指针变大。

所以 pimpl 不能让复制变快，它的价值在编译隔离和 ABI 稳定上。实现藏进了单独的类里，咱们改实现的时候，头文件就不用再暴露 std::string 和 int 这些成员了，依赖它的编译单元也不用重新编译，二进制接口（ABI）也就稳了。对象本身从三份成员瘦成了一根指针，头文件里的接口和 .cpp 里的实现也就分开了。

## 原来的写法什么时候还能用

把成员改成指针并不是白送的，所以咱们得看成员实际有多大，才能决定改了值不值。当成员真的大（几 KB 的数组、很大的 string），而且您要按值传递对象，或者要保住 ABI 的稳定，指针化或者 pimpl 才是对的做法。要是成员只是几十字节的小对象，您直接存值就好，这样的对象复制起来比指针版快得多。

## 参考

- [Pimpl idiom](https://en.cppreference.com/w/cpp/language/pimpl) 咱们讲 pimpl 的取舍时对照的就是这篇，它讲了惯用法的原理，还有实现方式的选择与编译隔离的好处。
- [std::unique_ptr](https://en.cppreference.com/w/cpp/memory/unique_ptr) 讲了独占所有权智能指针的完整语义，咱们托管 pimpl 指针靠的就是它。

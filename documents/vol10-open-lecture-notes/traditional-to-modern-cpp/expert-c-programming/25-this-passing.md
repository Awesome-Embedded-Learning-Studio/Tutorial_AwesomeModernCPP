---
title: "成员函数的 this 在哪：和 C 的 self 指针一样传进 rdi"
description: "本例在 -O0 下调用 point_sum 和 _ZNK5Point3sumEi 时都把地址放进 rdi，加数 10 放进 esi，再分别存到 -8(%rbp) 和 -12(%rbp)。开 -O2 后，GCC 为 C++ 版生成了直接接收成员值的局部版本。"
chapter: 17
order: 25
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "同一个 Counter，四个年代的写法：从结构体加函数指针到 spaceship 和 concepts"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 成员函数的 this 在哪：和 C 的 self 指针一样传进 rdi

这一篇是重读经典 C 系列的第二十五案。读到《C专家编程》里函数传参的话题，笔者用 `Point` 写了个求和的例子，拿 C 和现代 C++ 做了个对照。C 版咱们传了结构体的地址，可您在 C++ 里调用成员函数的时候，连取地址的操作都省了。那编译器把对象的地址放在哪儿了？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/25-this-passing/`。咱们在 Linux x86-64 上用的是 GCC 16.2.1，`c_style.c` 用的是 C17，`cpp_style.cpp` 用的是 C++17。两边都遵循 System V 的调用约定。比如调用方把地址放进了哪个寄存器，函数怎么知道去哪儿取？双方靠的就是这个约定。`assembly.sh` 分别筛选了 `-O0` 和 `-O2` 的汇编，下面的片段统一了缩进，中文注释是咱们补的。

## 两个版本

咱们看 C 版的 `c_style.c`：

```c
typedef struct Point { int x; int y; } Point;

int point_get_x(const Point* self) { return self->x; }
void point_set_x(Point* self, int v) { self->x = v; }
__attribute__((noinline)) int point_sum(const Point* self, int add) { return self->x + self->y + add; }

int main(void) {
    Point p = {1, 2};
    point_set_x(&p, 10);
    return point_sum(&p, point_get_x(&p));
}
```

到了 `cpp_style.cpp`，您留意一下，调用 `sum` 的时候咱们还要不要写 `&p`：

```cpp
struct Point {
    int x;
    int y;
    int get_x() const { return x; }
    void set_x(int v) { x = v; }
    __attribute__((noinline)) int sum(int add) const { return x + y + add; }
};

int main() {
    Point p{1, 2};
    p.set_x(10);
    return p.sum(p.get_x());
}
```

咱们在 C 版手动传了 `&p`，求和和取值用的是 `const Point*`，改值的 `point_set_x` 才收 `Point*`。而在 C++ 版里，咱们写 `p.set_x(10)` 就能改成员了。两边算出来的 `main` 返回值都是 22。

## 调用方汇编：对象地址怎么传

咱们看 `-O0` 下 C 版的 `main` 是怎么调用 `point_sum` 的：

```text
leaq  -16(%rbp), %rax       # 取 p 的地址
movl  %edx, %esi            # add 进 esi
movq  %rax, %rdi            # &p 进 rdi
call  point_sum
```

源码里咱们省下了 `&p`，可您看 C++ 版的 `call` 前面：

```text
leaq  -16(%rbp), %rax       # 取 p 的地址
movl  %edx, %esi            # add 进 esi
movq  %rax, %rdi            # &p 进 rdi
call  _ZNK5Point3sumEi
```

您把两段汇编放在一起看，`call` 的目标名字变了，前面准备实参的指令却一样。`leaq` 取出了 `p` 的地址，`movq` 把它放进了 `rdi`，`movl` 把加数放进了 `esi`。按照 x86_64 System V 的调用约定，咱们在第一个整数类参数的位置看到了 `self` 和 `this`。

咱们再从两个函数的开头各摘出保存参数的指令，得到的都是：

```text
movq  %rdi, -8(%rbp)        # self 或 this 存到栈上
movl  %esi, -12(%rbp)       # add 存到栈上
```

咱们从调用处一路跟进函数体，两个版本都把 `rdi` 里的地址存到了 `-8(%rbp)`，把 `esi` 里的加数存到了 `-12(%rbp)`。您光看函数开头的两条指令，倒是分不出传进来的指针在源码里叫 `self` 还是 `this`。

## -O2：this 指针被拆了

咱们把优化后的 C 版 `point_sum` 的函数体摘出来，返回之前只有三条计算和取数的指令：

```text
point_sum:
    movl  (%rdi), %eax      # self->x
    addl  4(%rdi), %eax     # self->y
    addl  %esi, %eax        # add
    ret
```

咱们看第一条 `movl` 取的是 `x`，后面的两条 `addl` 分别加上了 `y` 和传进来的加数。`rdi` 里仍是对象的地址，`esi` 里放的是加数。

您接着看 `assembly.sh` 输出的 C++ 函数体，名字后面多了个 `.isra.0`。这是 GCC 为这次调用生成的局部版本：

```text
_ZNK5Point3sumEi.isra.0:
    addl  %esi, %edi        # x + y
    leal  (%rdi,%rdx), %eax # (x+y) + add
    ret
```

这里咱们能看到过程间标量替换（IPA-SRA）的效果。求和函数只用到对象里的两个成员，GCC 就让这个局部版本直接接收它们的值。`x` 进了 `edi`，`y` 进了 `esi`，`add` 挪到了 `edx`。您在配套目录里跑 `g++ -std=c++17 -O2 -S cpp_style.cpp -o -`，再看 `main` 末尾的几行，连具体的值也算出来了：

```text
movl  $10, %edx             # add
movl  $2,  %esi             # y
movl  $10, %edi             # x
jmp   _ZNK5Point3sumEi.isra.0
```

咱们还看到 `main` 的末尾直接用 `jmp` 跳了过去，因为它要返回的就是求和结果。您把上面两段 `-O2` 的函数体对照一下，C 版用的是对外提供的 `point_sum`，而 C++ 版用的是 GCC 给当前调用方生成的局部版本。

您加上 `-fno-ipa-sra` 再编一遍，`main` 里调用的就又是 `_ZNK5Point3sumEi` 了。咱们在函数体里又能看到从 `(%rdi)` 和 `4(%rdi)` 取成员的指令了。

## 符号名

咱们回到未优化的汇编，只摘出 `call` 后面的名字：

```text
C:    point_sum
C++:  _ZNK5Point3sumEi
```

咱们按本机用的 Itanium C++ ABI 来读 `_ZNK5Point3sumEi`。`_Z` 是修饰名的开头，`N` 和 `E` 括起了嵌套名，`K` 才是成员函数的 `const` 限定。`5Point` 的 5 是类名的长度，`3sum` 的 3 是函数名的长度，最后的 `i` 表示参数 `int`。去掉成员函数的 `const`，您就会得到不带 `K` 的 `_ZN5Point3sumEi`。

咱们在[目标文件的符号名实验](../linkers-loaders-and-libraries/50-objects-and-symbols.md)里用的是 `nm` 和 `c++filt`。这里的脚本直接用 `nm -C` 还原名字，查的又是优化后的目标文件，所以您读到的 `Point::sum(int) const` 后面还带着克隆标记。

## 一张表

```text
            C                      C++
求和的参数  self(const Point*)     this(const Point*)
在哪        rdi                    rdi
谁传        调用方手动 &p           编译器自动 &p
符号名      point_sum              _ZNK5Point3sumEi
-O0 汇编    准备参数的指令相同       调用的目标名不同
-O2 优化    仍按地址读成员          局部版本直接收两个 int
```

## 这些差别提醒了什么

咱们读 `p.get_x()` 的时候，可以跟 C 版的 `point_get_x(&p)` 对着看。前者通过成员函数里的 `this` 访问 `x`，后者用的是咱们传进去的 `self`。

可您要是把 C 版的函数地址也放进了对象里，调用时就可能得通过函数指针去找目标了。咱们这里比较的是直接调用时如何传参，没有测间接调用的开销。

## 参考

- [this](https://en.cppreference.com/w/cpp/language/this) 讲的是 `this` 是一个 prvalue，指向调用成员函数的对象，`const` 成员函数里是 `const T*`。
- [Itanium C++ ABI 的名字修饰规则](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#mangling) 可以用来逐段核对 `_ZNK5Point3sumEi`。

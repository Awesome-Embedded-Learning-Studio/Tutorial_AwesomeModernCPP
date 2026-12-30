---
title: "手写函数表和虚函数：从对象地址找到求面积的函数"
description: "C 的 ShapeOps 和 C++ 的虚表都能用来选择求面积的函数。本机两版 Shape 都占 8 字节，Circle 都占 16 字节。对照完整汇编，看看编译器在哪些分支上还保留了间接调用。"
chapter: 17
order: 27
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
  - "成员函数的 this 在哪：和 C 的 self 指针一样传进 rdi"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 手写函数表和虚函数：从对象地址找到求面积的函数

这一篇是重读经典 C 系列的第二十七案。您用 C 写函数指针表的时候，算圆的面积得从表里找出算圆的那个函数。换成 C++ 的虚函数，咱们连表都没写，程序怎么知道该调谁？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/27-function-table-vs-virtual/`，`func_table.c` 和 `virtual.cpp` 都给圆和正方形提供了求面积和取名字的操作。咱们用 `run.sh` 比较输出和 `sizeof`，再用 `assembly.sh` 查分派的指令。咱们这里用的是 GCC 16.2.1，跑的是 x86_64 平台。

## C 版：手写 ops 表

咱们看 C 版的 `func_table.c`：

```c
typedef struct Shape Shape;
typedef struct ShapeOps {
    double (*area)(const Shape*);
    const char* (*name)(const Shape*);
} ShapeOps;

struct Shape {
    const ShapeOps* ops;
};

double shape_area(const Shape* s) { return s->ops->area(s); }
const char* shape_name(const Shape* s) { return s->ops->name(s); }

typedef struct Circle { Shape base; double r; } Circle;
static double circle_area(const Shape* s) { const Circle* c = (const Circle*)s; return 3.14159 * c->r * c->r; }
static const char* circle_name(const Shape* s) { (void)s; return "circle"; }
static const ShapeOps circle_ops = { circle_area, circle_name };
```

`Shape` 只有一个叫 `ops` 的成员，它指向一张存函数指针的表。`Circle` 把 `Shape base` 放在了第一个成员的位置，后面跟自己的数据，`circle_ops` 是一张静态的表，里面装的是两个函数指针。咱们调用 `shape_area(s)` 的时候，读的是 `s->ops`、取表里第 0 项、再调它，第一个参数传的是 `s` 自己。

咱们给圆和正方形各写了一张表，对应的名字是 `circle_ops` 和 `square_ops`。同类型的对象共用一张表，放进每个对象里的只是表的地址。这里 `Shape` 是 `Circle` 的首个成员，所以咱们确实拿到圆的 `base` 指针时，可以把它转回原来的圆指针。

## C++ 版：虚函数

到了 `virtual.cpp`，您找找看，刚才咱们手写的 `circle_ops` 到哪儿去了？

```cpp
struct Shape {
    virtual double area() const = 0;
    virtual const char* name() const = 0;
    virtual ~Shape() = default;
};

struct Circle : Shape {
    double r;
    explicit Circle(double r) : r(r) {}
    double area() const override { return 3.14159 * r * r; }
    const char* name() const override { return "circle"; }
};
```

咱们用的 GCC 在对象里放了一个虚表指针（vptr），对应着 C 版的 `ops`。它指向的虚函数表对应 `circle_ops`，咱们用 `nm -C` 查到的名字是 `vtable for Circle`。C 版里咱们写 `{ { &circle_ops }, 2.0 }` 的时候给了表的地址，C++ 版在构造对象时由编译器替咱们填好这个地址。

## 面积和对象的大小

咱们把两版都跑了一遍，下面贴的是 C++ 版。C 版最后一行还打印了 `ShapeOps` 自身的大小，下面只比较两边都有的部分：

```text
circle area=12.57
square area=9.00
sizeof Shape=8 Circle=16
```

本机两版的 `Shape` 都是 8 字节，放的是 C 的 `ops` 或 C++ 实现用的 vptr。加上存半径的 `double`，咱们量到的 `Circle` 都是 16 字节。光凭量出来的大小相同，可不能把两种对象当成布局兼容的类型来互换。

## 从对象读到的究竟是什么

咱们已经量过对象的大小了。可要知道程序怎么找到算面积的函数，咱们得跟进 C 版的 `shape_area` 看一眼：

```text
shape_area:
    movq  (%rdi), %rax        # 读 s->ops
    jmp   *(%rax)             # 跳到表里第 0 项
```

您再看 `assembly.sh`，它从 C++ 版的 `main` 里只筛出了几条指令。输出里的 `movq (%rdx), %rax` 和 `call *%rax` 挨在一起，执行的时候可不一定相邻。咱们在配套目录运行 `g++ -O2 -S virtual.cpp -o -`，从循环里把取下一个对象的几行连续摘出来：

```text
    movq  (%r15), %rdi        # shapes[i]，对象地址
    movq  (%rdi), %rdx        # 对象里的 vptr
    movq  (%rdx), %rax        # 表中第 0 项，area 的地址
    cmpq  %r12, %rax          # 和已知的函数地址比较
```

您看，拿到 `area` 的地址以后，GCC 还拿它和已知的函数地址做了比较。目标跟已知的函数对得上，就能直接用展开的计算过程。都对不上才会转到另外的分支，咱们在那里看到了 `call *%rax`。

C 版的 `shape_area` 调完函数就可以返回了，所以在这里用的是 `jmp`，咱们管它叫尾调用。您再看 C 版自己的循环，里面也有间接的 `call`。咱们能对照的是读表的过程：在本机的虚表指针指向的位置，第 0 项放的是 `area` 的地址，第 1 项放的是 `name` 的地址。C 的 `ShapeOps` 则是两个有名字的函数指针成员。

## 谁写表

```text
              C 版                     C++ 版
表            static const ShapeOps   编译器生成 vtable for Circle
表指针        const ShapeOps* ops     隐式 vptr
填表指针      { { &circle_ops }, 2.0 }    构造时由编译器填写
向下转换      (const Circle*)s        不用转，成员函数直接访问 r
析构          示例没有析构操作          Shape 有虚析构函数
类型信息      name 返回自定名称         虚表关联运行时类型信息（RTTI）
```

咱们手写 C 版时得声明表和表指针，创建圆时还得把表的地址填进去。到了 `circle_area` 里，咱们又把指针转回了 `const Circle*`。换成 `Circle::area` 就可以直接读对象的成员 `r`。您还会看到 `Shape` 声明了虚析构函数，便于通过基类指针正确销毁动态创建的派生对象。

表里说的 RTTI 就是运行时类型信息。咱们从 `nm -C` 的输出中只摘名字带 `vtable for` 的行，把地址列省去了：

```text
V vtable for Circle
V vtable for Square
U vtable for __cxxabiv1::__class_type_info
U vtable for __cxxabiv1::__si_class_type_info
```

咱们能看到圆和正方形各自的虚表符号。后两行开头的 `U` 表示引用的定义在别处。按这里用的二进制接口，虚表还有指向类型信息的条目，您可以用 `typeid(*p)` 查询多态对象的动态类型。C 版的 `name` 只负责返回咱们写进去的名字，跟查询动态类型的机制是两回事。

## 加一个新形状

假如咱们再加一个 `Triangle`，C 版就得写相应的结构体、两个函数和 `triangle_ops`。C++ 版里咱们写派生类并覆盖两个成员函数。两边还得在 `main` 里把三角形加到待计算的对象里，原来的求面积操作倒是不用改。

咱们把问题反过来想，要是给形状加一个求周长的操作，C 版的 `ShapeOps` 就得增加成员，再补齐各张表的内容。C++ 版里咱们可以给 `Shape` 增加纯虚函数 `virtual double perimeter() const = 0`，要创建对象的具体类都得有相应的实现。

## 这些差别提醒了什么

读到 `x->ops->foo(x)` 的时候，咱们可以顺着 `ops` 找到表的初始化位置。读到 `x->foo()` 的时候，您还得查 `foo` 是不是虚函数、对象实际属于哪个类。

咱们比较的是本机生成的代码，没量两版的运行时间。要是您关心具体循环的开销，别拿独立转发函数的尾跳转去跟循环里的一条 `call` 比。

## 参考

- [虚函数](https://en.cppreference.com/w/cpp/language/virtual) 说明了按对象的动态类型选择最终覆盖函数的规则。
- [Itanium C++ ABI: Vtable Layout](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#vtable) 讲的是 vtable 的布局，前面是 offset-to-top 和 typeinfo，后面是函数指针，和 `ShapeOps` 表的差别。
- [成员函数的 this 在哪：和 C 的 self 指针一样传进 rdi](25-this-passing.md) 里讲了对象地址怎么传到函数里。

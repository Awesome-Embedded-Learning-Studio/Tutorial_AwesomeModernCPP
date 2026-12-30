---
title: "malloc 对 placement new：同一个地址上，42 和 73 中间能读什么"
description: "在同一块存储上构造两回 Reading，析构后比较地址仍为 1。普通函数里的成员访问通过了语法检查，常量求值却报了生存期错误。"
chapter: 17
order: 1
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存管理
  - 内存安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "在一块原始内存上构造两次对象：placement new、生存期和 std::launder"
cpp_standard: [20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# malloc 对 placement new：同一个地址上，42 和 73 中间能读什么

这一篇是重读经典 C 系列的第一案，写给接手了 C 的内存池，准备往里放 C++ 对象的您。池子给了咱们一个地址，咱们在那里构造了一个对象并读到了 `42`。要是对象已经析构了，存储却还没归还给原来的池子，您能沿着原来的指针再读一遍吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/01-address-storage-object/`。您在目录里执行 `./run.sh` 就能跑两版。咱们用的编译器是 GCC 16.2.1，实验的平台是 x86_64。脚本用编译器的 C17 档编 `storage.c`，用它的 C++20 档编 `lifetime.cpp`。地址的数值每回都可能变，所以程序直接比较两个地址是否相等，相等时印的就是 `1`。脚本还会单独编两段都想读取已析构对象的代码，您能对照着看编译器在哪儿报错。

## C 的读数从哪儿来

```c
Reading* p = malloc(sizeof *p);
if (!p) return 1;
*p = (Reading){42};
printf("C: bytes=%zu value=%d\n", sizeof *p, p->value);
free(p);
```

`Reading` 唯一的成员是 `int value`。咱们跑出来的是 `C: bytes=4 value=42`。请您把中间那行赋值遮掉看一眼，余下的 `malloc` 只收到了一个字节数，哪里有人把 `42` 交给它呢？咱们没有去读没写过的值。

## C++ 把构造放在哪儿

C++ 版给 `Reading` 写了接收整数的构造函数，还写了一个函数体为空的析构函数。您要是直接写 `auto* owned = new Reading(42)`，拿到指针时对象就已经构造好了。读完再执行 `delete owned` 就连对象占的存储也一起释放了。要想留下原来的存储再用一回，咱们换个写法：

```cpp
void* slot = std::malloc(sizeof(Reading));
if (!slot) return 1;
auto* p = ::new (slot) Reading(42);
std::printf("placement: same=%d value=%d\n", p == slot, p->value);
p->~Reading();
std::printf("after: same=%d\n", static_cast<void*>(p) == slot);
auto* q = ::new (slot) Reading(73);
std::printf("reused: same=%d value=%d\n", q == slot, q->value);
q->~Reading();
std::free(slot);
```

`::new (slot)` 用的是定位构造（placement new）。括号里的地址告诉它去哪里构造，后面的 `42` 才是传给构造函数的实参。咱们把普通 `new` 的结果也放进来比：

```text
new: value=42
placement: same=1 value=42
after: same=1
reused: same=1 value=73
```

请您留意 `after` 少印了什么。咱们把 `p` 转成 `void*` 比较的是存储地址，省掉了对 `p->value` 的读取。按 C++20 的生存期规则，这个类对象在析构函数开始执行时就结束了生存期。从析构函数返回的那一刻起，到 `q` 指向的新对象构造好之前，您拿得出地址，可那里没有活着的 `Reading` 供您读成员。

## 把那行读取交给编译器

脚本打开了 `DEAD_RUNTIME`，在源码里加了一行读取 `p->value` 的语句，位置就在 `after` 和下一回构造之间的空档里。G++ 的 `-fsyntax-only` 放行了。咱们再打开 `DEAD_CONSTANT`，改用局部对象在常量求值时做同样的读取，排除动态分配的影响：

```cpp
constexpr int read_dead()
{
    Reading r(42);
    Reading* p = &r;
    p->~Reading();
    return p->value;
}
constexpr int result = read_dead();
```

咱们用函数的返回值初始化 `result`，编译器得算出合法的常量。您看它报了什么错（略去文件位置）：

```text
error: accessing 'r' outside its lifetime
```

::: warning 析构后读成员的 `DEAD_RUNTIME` 只做语法检查，别运行它来猜旧值
在这里读已经析构的对象成员属于未定义行为，C++20 没有规定您会读出哪个数。不过也别把例子推到所有类型上。C++20 的 `malloc` 可以隐式创建某些类型的对象，可咱们这个类有自定义的构造和析构，光有分配好的存储还不够。
:::

## 一张表

| 咱们停下来的位置 | 存储还在吗 | 这时能从哪里取读数 |
| --- | --- | --- |
| C 版给 `*p` 赋完值 | 在 | 从 `p->value` 读到 42 |
| C++ 版刚拿到 `slot` | 在 | 还没有构造 `Reading` |
| 定位构造返回了 `p` | 在 | 从 `p->value` 读到 42 |
| `p->~Reading()` 已返回 | 在 | 只能按存储看待这里，不能读该成员 |
| 再构造返回了 `q` | 在 | 从 `q->value` 读到 73 |

## 这些差别提醒了什么

您要是给内存池加了一个 `occupied` 标志，它表示槽位已经分配了，还是对象已经构造好了？咱们回到 `after` 那一行，槽位还占着而对象已经没了。池子要是遍历所有已分配的槽位去读成员，就会把两回构造之间的空档也算进去。咱们可以等对象构造好了再把槽位交给遍历函数，在析构前把它从可遍历的集合中取走。

## 参考

- [cppreference：对象的生存期](https://en.cppreference.com/w/cpp/language/lifetime.html)，对照生存期结束后指针还能怎么用。
- [cppreference：std::malloc](https://en.cppreference.com/w/cpp/memory/c/malloc.html)，核对分配的存储与隐式创建对象的关系。

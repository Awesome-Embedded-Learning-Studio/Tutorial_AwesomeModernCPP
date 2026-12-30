---
title: "longjmp 跳过了析构，throw 没有：跨作用域清理的两条路"
description: "用 Guard 的构造和析构记录对比 longjmp、throw 和 goto。若换成抛出和捕获异常会调用自动对象的非平凡析构函数，原来的非局部跳转在 C++ 中就是未定义行为。"
chapter: 17
order: 26
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "写了析构就得多写四个：三法则、五法则、零法则"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# longjmp 跳过了析构，throw 没有：跨作用域清理的两条路

这一篇是重读经典 C 系列的第二十六案。您把 C 里的 `setjmp` 和 `longjmp` 搬到 C++ 时，得看跳回去的路上有哪些对象本该析构。咱们让一个局部对象在析构时打印自己的名字，再跟抛出异常的版本比一比。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/26-longjmp-vs-exception/`，咱们准备了四个文件：`longjmp_c.c` 是 C 版，`longjmp_skips_dtor.cpp` 是 C++ 版的 `longjmp`，`exception_runs_dtor.cpp` 是 C++ 版的 `throw`，`cleanup_table.cpp` 是 `goto` 跳出作用域的写法。`run.sh` 帮咱们把四个文件各编一遍跑一遍，再用 UBSan 跑了一遍 `longjmp` 版。用的编译器是 GCC 16.2.1。

## C 版：跳回仍在执行的 main

C 版的代码在 `longjmp_c.c` 里，咱们直接看：

```c
#include <setjmp.h>
#include <stdio.h>

jmp_buf buf;

void inner(void) {
    puts("  in inner, about to longjmp");
    longjmp(buf, 1);
}

int main(void) {
    if (setjmp(buf) == 0) {
        inner();
        puts("  never printed");
    } else {
        puts("  back in main after longjmp");
    }
    puts("  main continues");
    return 0;
}
```

咱们第一次执行 `setjmp(buf)`，它把返回所需的执行环境保存在 `buf` 里，返回了 0。`inner` 里的 `longjmp(buf, 1)` 让执行回到这个位置，这回咱们得到的返回值是 1，所以 `main` 走了 `else` 分支。您留意一下，保存环境的函数这时候还没返回。要是它已经返回了，再跳回去的行为在 C 里也没有定义。

```text
  in inner, about to longjmp
  back in main after longjmp
  main continues
```

## C++ 版：longjmp 跳过了析构

咱们把 C 版的结构照搬进 `longjmp_skips_dtor.cpp`，加了一个带析构的 `Guard`：

```cpp
struct Guard {
    std::string name;
    explicit Guard(const char* n) : name(n) { std::printf("  construct %s\n", name.c_str()); }
    ~Guard() { std::printf("  destruct  %s\n", name.c_str()); }
};

std::jmp_buf buf;

void inner() {
    Guard g("inner");
    std::puts("  in inner, about to longjmp");
    std::longjmp(buf, 1);                  // 跳走，g 的析构不会被调
}

int main() {
    Guard outer("outer");
    if (setjmp(buf) == 0) {
        inner();
        std::puts("  never printed");
    } else {
        std::puts("  back in main after longjmp");
    }
    std::puts("  main continues");
    return 0;
}
```

咱们跑出来的输出是这样的：

```text
  construct outer
  construct inner
  in inner, about to longjmp
  back in main after longjmp
  main continues
  destruct  outer
```

咱们看到了 `construct inner`，可咱们没看到 `destruct  inner`。您可别急着据此断定泄漏了堆内存，`std::string` 保存这样的短名字未必需要单独分配。要是析构函数管的是释放锁或关闭文件，跳过它就可能漏掉必要的清理。

咱们可以照 [C++ 对非局部跳转的规定](https://eel.is/c++draft/csetjmp.syn) 做个判断：假如把返回点和跳转换成 `catch` 和 `throw`，有自动存储期对象需要执行非平凡的析构函数吗？拿 `g` 来说，咱们亲手给 `Guard` 写了析构函数体，哪怕把打印语句删了只留下空函数体，它也属于非平凡的析构函数。所以原来的跳转是未定义行为。

脚本用 UBSan（未定义行为检查器）跑了这个例子，咱们没有看到报告。咱们另给编译器显式加上 `-Wclobbered` 也没收到警告。这个选项关心的是跳转后可能改变的变量值，您不能拿它来判断析构有没有遗漏。

## C++ 版：throw 走栈展开

咱们在 `exception_runs_dtor.cpp` 里把 `longjmp` 换成 `throw`：

```cpp
void inner() {
    Guard g("inner");
    std::puts("  in inner, about to throw");
    throw std::runtime_error("from inner");   // g 的析构会被调
}

int main() {
    Guard outer("outer");
    try {
        inner();
        std::puts("  never printed");
    } catch (const std::exception& e) {
        std::printf("  caught: %s\n", e.what());
    }
    std::puts("  main continues");
    return 0;
}
```

咱们跑一遍，得到的输出：

```text
  construct outer
  construct inner
  in inner, about to throw
  destruct  inner
  caught: from inner
  main continues
  destruct  outer
```

您看，`destruct  inner` 在 `caught` 之前就打出来了。从抛出点退到匹配的 `catch` 时，咱们离开了 `g` 所在的作用域，已经构造好的局部对象会按构造的逆序析构。这个过程就叫作栈展开了。`outer` 的作用域还没结束，所以它留到了 `main` 退出。

## goto 跳出作用域：也调析构

`cleanup_table.cpp` 里咱们验了 C++ 的 `goto`。配套程序定义了一个结构体 `D`，它的析构函数会打印 `D destructed`。咱们只摘 `main` 里跳出作用域的部分：

```cpp
{
    D d;
    goto out;
}
out:
std::puts("  after goto out");
```

咱们看到 `D destructed` 在 `after goto out` 之前打出来了。这里的 `goto` 在同一个函数内跳出了 `d` 的作用域，按 C++ 的要求就得析构它。即使编译器能看到 `longjmp` 完整的调用路径，刚才的限制也照样成立。

## 一张表

```text
本例          能否跨函数    本次看到的清理                 C++ 如何判断
longjmp       能            没打印 inner 的析构记录        本例行为未定义
throw         能            捕获前析构了 inner             栈展开
goto          不能          到标签前析构了 d               离开作用域
```

咱们不妨再看 `outer`，它也有非平凡的析构函数，可跳回 `main` 时还没离开它的作用域。光数栈上的对象，判断不了这次跳转是否合法。

## 这些差别提醒了什么

您要是读到用 `setjmp` 处理错误的 C 库，得从它保存环境的位置找到可能调用 `longjmp` 的地方。咱们尤其要查中间有没有经过 C++ 回调。

写 C++ 代码时咱们可以用异常或返回值报告错误。要调的 C 库偏偏用 `longjmp`，怎么办？咱们可以把 `setjmp` 和对库的调用放进一个 C 函数里，跳回来以后再把库的错误码交给调用方。要是库还会回调您的 C++ 代码，您得顺着回调再查一遍，看 `longjmp` 会不会跳过本该执行的析构函数。

## 参考

- [longjmp](https://en.cppreference.com/w/cpp/utility/program/longjmp) 说明了保存环境的有效期和 C++ 对析构的限制。
- [throw](https://en.cppreference.com/w/cpp/language/throw) 讲的是栈展开，中间栈帧的自动存储期对象按构造逆序析构。
- [goto](https://en.cppreference.com/w/cpp/language/goto) 分别讲了跳出作用域时的析构和跳入作用域的限制。

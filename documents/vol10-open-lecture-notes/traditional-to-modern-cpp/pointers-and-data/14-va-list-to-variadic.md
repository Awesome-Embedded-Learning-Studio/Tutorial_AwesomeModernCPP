---
title: "va_list 对可变参数模板：3 个数只报 2 个，最大值从 9 变成了 7"
description: "重做 max_list 和迷你 sprintf。少报一个数时 C 版只读到 7，错传 double 则通过语法检查。C++20 用类型约束和 std::format 分别检查实参及格式串。"
chapter: 17
order: 14
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 模板
  - concepts
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "void* 对函数模板：同为 4 字节，交换后计数变成了 1069547520"
cpp_standard: [20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# va_list 对可变参数模板：3 个数只报 2 个，最大值从 9 变成了 7

这一篇是重读经典 C 系列的第十四案，写给用 `va_arg` 一项项取过参数的您。咱们把 `3`、`7`、`9` 交给 `max_list`，再把结果写成了 `max=9`。如果求最大值时漏算了一项，您会去查比较的那行，还是去查调用处排在最前面的那个数？末尾也留了一版迷你 `sprintf` 请您试写。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/14-va-list-to-variadic/`。您在目录里运行 `./run.sh`，脚本用 GCC 16.2.1 的 C17 档编 `list.c`，用它的 C++20 档编 `pack.cpp`。咱们会跑正常调用和少报个数的调用。至于把 `double` 取成 `int` 的写法，还有拿整数格式去印字符串的调用，咱们只看编译器的诊断，不执行有问题的代码。

## C 版的第一个数不参与比较

```c
static int max_list(unsigned count, ...)
{
    va_list args;
    va_start(args, count);
    int best = va_arg(args, int);
    for (unsigned i = 1; i < count; ++i) {
        int value = va_arg(args, int);
        if (value > best) best = value;
    }
    va_end(args);
    return best;
}
```

咱们要求调用方给出正的 `count`，后面跟着的 `int` 实参个数得恰好等于 `count`。`va_start` 初始化了 `args`，而 `va_arg(args, int)` 每次按 `int` 取出下一个实参。您看循环前的 `best`，函数还没检查循环条件就已经取了一个数。正常的调用写成 `max_list(3, 3, 7, 9)`，开头的两个 `3` 长得一样，只有后面的那个才参加比较。

```text
C: max=9 length=5 short_count=7
```

`short_count` 印的是 `max_list(2, 3, 7, 9)` 的返回值。函数取了 `3` 和 `7` 就停了，后面的 `9` 根本没读到。少取一项就能让咱们稳定地重现这个错误。如果您反过来多报一个，让 `va_arg` 去取并不存在的实参，就没有能拿来比较的可靠结果了。

## 模板从实参本身拿到类型和个数

```cpp
template<class First, class... Rest>
    requires std::same_as<First, int> && (std::same_as<Rest, int> && ...)
int max_list(First first, Rest... rest)
{
    ((first = std::max(first, rest)), ...);
    return first;
}
```

您写 `max_list(3, 7, 9)`，第一个实参直接用作比较的初值，剩下的组成参数包 `rest`。函数体里的逗号折叠把更新 `first` 的动作依次用于 `7` 和 `9`。这回您不必另报一次个数，最前面的 `3` 也参加了比较。

您再看函数声明里的 `requires`。咱们特意要求每个推导出来的类型都是 `int`，头一个实参的类型也不例外。咱们这回去掉了原来排在末尾的数，只留下了两项参加比较。脚本又把第二项换成了 `7.5`，C 版按实际个数写成了 `max_list(2, 3, 7.5)`。咱们开了 `-Wall -Wextra -Werror`，它仍然通过了语法检查。而 G++ 检查 `max_list(3, 7.5)` 时，给出了下面的诊断（略去位置）：

```text
error: no matching function for call to 'max_list(int, double)'
```

::: warning C 版没报警，不表示它会把 7.5 转成 7
省略号里传进来的实参是 `double`。C17 的 `va_arg(args, int)` 却要求按 `int` 取，类型不匹配在这里就成了未定义行为。咱们上面实测得到的 `7` 来自少取一项，跟传错类型的调用无关。
:::

## 迷你 sprintf 里谁看得懂格式串

C 版把排版交给了 `vsnprintf`，咱们自己接收可变实参，把缓冲区的容量也传进去，再把需要的字符数还给调用方：

```c
static int mini_sprintf(char* out, size_t capacity, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(out, capacity, fmt, args);
    va_end(args);
    return n;
}
```

配套用的格式串是 `"max=%d"`。咱们确认 `n` 非负且小于容量才用缓冲区里的文本，因为还得给结束符留出最后的一格。到了 C++20 版，咱们用下面的表达式生成字符串：

```cpp
auto text = std::format("max={:d}", best);
```

咱们把 `text` 和它的长度印在一起，得到的是 `C++: max=9 length=5`。这里的长度同样不含结束符。

咱们把 `"bad"` 塞给要求整数的格式。C 编译器开了 `-Wformat=2`。自己写的 `mini_sprintf` 没给 GCC 提供格式检查标注，所以调用通过了。可您换成直接调 `sprintf`，GCC 就认得这个函数的格式串了，开了 `-Werror=format` 就会把警告当成错误。C++ 这边用不着额外的选项，本机的 `std::format` 在编译时就检查字面量。下面各摘了一行诊断：

```text
error: format '%d' expects argument of type 'int', but argument 3 has type 'char *' [-Werror=format=]
error: call to consteval function 'std::basic_format_string<char, const char (&)[4]>("{:d}")' is not a constant expression
```

## 一张表

| 咱们改坏了哪里 | C17 这回的表现 | C++20 这回的表现 |
| --- | --- | --- |
| 少报一项 | 最大值为 7 | 不另传个数，三项得到 9 |
| 把一项换成 `double` | 调用通过检查，不能按 `int` 取 | `requires` 不满足 |
| 用整数格式印字符串 | 自写包装通过，直接调 `sprintf` 有格式警告 | 字面量格式串检查报错 |

## 试写：只给迷你格式化函数留两种格式

请您试着不调用 `vsnprintf`，自己写个只认 `%d` 和 `%%` 的格式串扫描函数。后一个只输出一个百分号而不取实参。咱们还得保留容量参数，让调用方能区分刚好装下和发生了截断。再拿 `max=9` 测的时候，您可以分别给能放下结束符和放不下结束符的空间。C++ 版也试着用 `std::format` 生成同样的文本，把您实际写入的字符数和需要的字符数分开比。

## 这些差别提醒了什么

看到老代码的省略号，咱们可以接着找它靠什么确定下一项的类型。`max_list` 把 `int` 写在了函数体里。换到迷你格式化函数，您在格式串里写了 `%d`，`vsnprintf` 就按 `int` 取对应的实参。改成模板以后允许一起传的类型有哪些，仍要由您写在接口上。光把省略号换个地方可没有上面那个只收整数的限制。

## 参考

- [cppreference：va_arg](https://en.cppreference.com/w/c/variadic/va_arg.html) 和 [vsnprintf](https://en.cppreference.com/w/c/io/vfprintf.html)，核对参数类型、容量和返回值。
- [cppreference：折叠表达式](https://en.cppreference.com/w/cpp/language/fold.html)，看逗号怎样展开参数包。
- [cppreference：std::format](https://en.cppreference.com/w/cpp/utility/format/format.html)，看字面量格式串的编译期检查。

---
title: "goto cleanup 对 RAII：加了第 4 个失败出口，谁还关了 1 次文件"
description: "同一个文件复制函数，在第 1、2、3 字节读不到数据时都关闭输入。新增分支直接返回，C 版漏关了 1 个文件，C++ 的局部对象仍调用了 fclose。"
chapter: 17
order: 11
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
  - 智能指针
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "malloc 对字符串构造：释放了 32 字节的对象空间，怎么还漏了 257 字节"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# goto cleanup 对 RAII：加了第 4 个失败出口，谁还关了 1 次文件

这一篇是重读经典 C 系列的第十一案，写给在文件处理函数末尾维护过 `cleanup:` 的您。咱们原来只要求读满三个字节，现在多了一个要求，末尾是 `!` 的记录也不能写出去。加一行判断就够了，可您写完 `return 4`，输入文件还开着吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/11-error-cleanup-raii/`。您在目录里跑 `./run.sh`，脚本会用 GCC 16.2.1 的 C17 档编 `manual.c`，用它的 C++17 档编 `scoped.cpp`。咱们让脚本依次准备了空文件、`A`、`AB`、`ABC` 和 `AB!`。每回的临时输出文件都由 `main` 提供，而 `copy_record` 自己打开输入文件，等读满了一条记录并且检查通过才写出去。

咱们只数函数内部对输入文件的 `fclose` 调用。`written` 是返回后查到的输出文件位置，`closes` 是关闭输入的次数。这样您就不会把 `main` 负责的输出文件也算到里面去了。

## C 版把关闭的动作放在末尾

下面摘的是成功打开输入后的三次读取。每回要读下一个字节的时候，咱们都把读不到时该交给上层的返回码放进 `result`：

```c
int result = 1;
int a = fgetc(in);
if (a == EOF) goto cleanup;
result = 2;
int b = fgetc(in);
if (b == EOF) goto cleanup;
result = 3;
int c = fgetc(in);
if (c == EOF) goto cleanup;
```

为了查出漏关的文件，咱们在打开输入时把文件指针也存进了 `pending`。到了 `cleanup`，咱们调用 `fclose(in)` 后把 `pending` 置空，给计数器加一后返回的就是 `result`。输出里的 `pending` 为零，表示没有等着测试程序补关的输入文件。您拿只有两个字节的 `AB` 试，第三回就取不到字符了。程序印出的是：

```text
input=[AB]
C: result=3 written=0 closes=1 pending=0
C++: result=3 written=0 closes=1
```

这里的 `EOF` 只表示这回没取到字符。咱们给的文件确实短了，不过实际读文件还可能遇到输入错误，想分辨原因得再检查流的错误标志。

## C++ 版把关闭交给局部对象

咱们再拿 `AB` 试一回。这回咱们把 `fopen` 返回的指针交给局部对象 `in`。它的类型是 `std::unique_ptr`，给它配的删除器 `CloseInput` 会在对象销毁时调用 `fclose`。用对象的生存期来管理资源，这就是咱们说的 RAII。您顺着下面的代码读到第三次 `fgetc`，看看接下来执行的是哪个 `return`：

```cpp
std::unique_ptr<std::FILE, CloseInput> in(std::fopen(path, "rb"));
if (!in) return -1;
int a = std::fgetc(in.get());
if (a == EOF) return 1;
int b = std::fgetc(in.get());
if (b == EOF) return 2;
int c = std::fgetc(in.get());
if (c == EOF) return 3;
if (c == '!') return 4;
```

`in.get()` 借给 `fgetc` 的只是指针，文件的关闭仍由 `in` 负责。您看每个 `return` 都直接写了返回码，因为离开函数的时候局部对象要析构，非空的 `in` 会调用咱们指定的关闭函数。要是 `fopen` 失败了，里面存的就是空指针，自然也没有要关的文件。

## 在两边都写上 return 4

按照手动清理版原来的写法，咱们得把 `result` 设为 `4` 再跳到 `cleanup`。脚本又加上 `-DMISSED_CLOSE` 编了一回，只把新增的分支改成直接 `return 4`。您看同一份输入得到的结果：

```text
input=[AB!]
C: result=4 written=0 closes=1 pending=0
C++: result=4 written=0 closes=1
C missed: result=4 written=0 closes=0 pending=1
```

您要是只验错误码和输出长度，三个程序给出的结果都符合要求。咱们在末行 `C missed` 里读到了 `pending=1`，这才发现函数返回时还没关掉打开的输入文件。测试程序留了一份指针，在印完结果之后替漏关的版本补了 `fclose`，这一步没算进函数内部的次数。

## 一张表

| 输入 | 函数返回码 | 写出字节 | C 走清理处关了几次 | C++ 关了几次 |
| --- | --- | --- | --- | --- |
| 空文件 | 1 | 0 | 1 | 1 |
| `A` | 2 | 0 | 1 | 1 |
| `AB` | 3 | 0 | 1 | 1 |
| `ABC` | 0 | 3 | 1 | 1 |
| `AB!` | 4 | 0 | 1，若直接返回则为 0 | 1 |

::: warning 调用了关闭函数，还得看它有没有成功
您尤其要留意输出流的关闭结果，缓冲的数据可能到关闭时才写出去。配套里 `main` 明确检查了关闭输出的返回值。`CloseInput` 也把关闭输入时有没有失败留给了外层检查，析构函数本身没有向外抛出异常的路径。
:::

## 这些差别提醒了什么

咱们改 C 的错误分支时，可以从 `fopen` 成功的那一行往下找每个出口，看看它走的是不是 `cleanup` 那段清理代码。改 C++ 时您可以换个问法：文件打开了，到哪一行才交给负责关闭的对象？如果中间还隔着一段能提前返回的代码，那一段仍要由您自己处理。

## 参考

- [cppreference：RAII](https://en.cppreference.com/w/cpp/language/raii.html)，看资源与局部对象的生存期怎样对应。
- [cppreference：unique_ptr 的析构函数](https://en.cppreference.com/w/cpp/memory/unique_ptr/~unique_ptr.html)，核对何时调用自定义删除器。

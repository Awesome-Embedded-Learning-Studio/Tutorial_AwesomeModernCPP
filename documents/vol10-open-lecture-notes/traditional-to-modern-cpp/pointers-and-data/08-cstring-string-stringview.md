---
title: "C 字符串对 string 和 string_view：改了 1 个字符，哪 2 份仍是 green"
description: "对同一组 5 个字符做复制和借用，改写首字母后副本仍是 green。取 3 个字符的视图交给只收指针的接口，多印了 1 个字符。"
chapter: 17
order: 8
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "结束符对显式长度：读进 5 字节，strlen 却只数了 2 个"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# C 字符串对 string 和 string_view：改了 1 个字符，哪 2 份仍是 green

这一篇是重读经典 C 系列的第八案，写给打算把收到的名字保存下来，下一回再显示的您。调用方借给咱们一个装着 `green` 的数组，等函数返回了又把开头改成大写。您想显示的是当时收到的拼法，还是现在数组里的拼法？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/08-cstring-string-stringview/`。咱们跑 `./run.sh`，用 GCC 16.2.1 的 C17 和 C++17 档分别编 `text.c`、`text.cpp`。两版都只改了数组的首字母，用的还是原来的缓冲区。脚本还会请 Clang 23.1.7 带上 `-Wdangling-gsl` 检查借用临时字符串的代码，您看到的只是编译诊断。

## C 字符串也能复制，也能借

```c
char source[] = "green";
const char* borrowed = source;
char copy[sizeof source];
memcpy(copy, source, sizeof source);
source[0] = 'G';
```

```text
C: bytes=6 source=Green pointer=Green copy=green
```

`borrowed` 和 `source` 指向同一串字符的开头。`const` 限制了您经由 `borrowed` 修改字符，可调用方仍然能改写 `source` 里的字符。右边的 `copy` 才有自己的一块数组，咱们把末尾的零也复制进去了，所以它还能独立地按 C 字符串印出来。

## 换成 string 和 string_view 再改一回

```cpp
char source[] = "green";
std::string copy(source);
std::string_view view(source);
std::string_view part = view.substr(1, 3);
source[0] = 'G';
```

```text
C++: size=5 source=Green view=Green string=green
part=ree c_string=reen
```

咱们构造 `std::string` 时把字符复制了过去。`std::string_view` 记下的是从哪里开始、往后看多长，所以 `view` 跟着 `source` 变成了 `Green`。这回的 `5` 是字符数，上一段的 `6` 是数组连结束符一起占的字节数。

请您再看第二行。`part` 从 `r` 起只取了三个字符，按视图输出的就是 `ree`。可配套里紧接着还写了 `std::cout << part.data()`，交给输出流的只剩一个字符指针，所以输出流得往后找零。原数组末尾的 `n` 还在，于是它也印出来了。咱们敢这样演示，是因为知道这个数组的末尾确实有零。

::: warning 视图结束的位置不保证有零
如果您拿到的是任意一段字符，就不能把 `part.data()` 单独交给要求零结尾的函数。接口能收长度的话就一起传。非得要一份零结尾的副本，您可以在调用期间保留一个由 `part` 构造的 `std::string`。
:::

## 临时字符串能借到哪一行

请您比较下面两种初始化。第一段咱们在程序里真跑了，而第二段只交给编译器检查：

```cpp
std::string owner("green");
std::string_view live = owner;
owner[0] = 'G';
std::cout << "named owner: " << live << '\n';
```

```cpp
std::string_view dead = std::string("green");
std::cout << dead << '\n';
```

第一段印了 `named owner: Green`。您再看第二段的 `dead`，咱们用字面量构造了临时 `std::string`，`dead` 借的是临时字符串持有的字符。用来构造字符串的字面量还在，临时字符串却在声明所在的完整表达式结束时就销毁了。Clang 把警告指向了右边的 `std::string("green")`，下面略去了文件位置：

```text
warning: object backing the pointer will be destroyed at the end of the full-expression [-Wdangling-gsl]
```

等程序走到了输出语句，视图已经悬垂了，也就是里面的地址不再指向能供您读取的那段字符。咱们不能用屏幕上有没有凑巧留下旧字样来判断它还可不可用。

## 一张表

| 保存名字的写法 | 谁保管字符 | 改完 `source[0]` 后读到什么 |
| --- | --- | --- |
| C 的 `char copy[sizeof source]` 加复制 | 新数组 | `green` |
| C 的 `const char* borrowed` | 原数组 | `Green` |
| C++17 的 `std::string copy` | 新字符串 | `green` |
| C++17 的 `std::string_view view` | 原数组 | `Green` |

## 这些差别提醒了什么

假设咱们循环读名字，每回都把下一行读进原来的缓冲区。即使数组的生存期一直延续到程序结束，保存下来的视图也留不住上一行的拼法。您要存历史记录，就得在缓冲区改写之前复制里面的字符。要是只想把当前行的几个字段交给解析函数，用视图就很方便了，前提是解析函数用完就不再保留借来的字符地址。

## 参考

- [cppreference：std::basic_string_view](https://en.cppreference.com/w/cpp/string/basic_string_view.html)，核对视图的失效条件。
- [cppreference：临时对象的生存期](https://en.cppreference.com/w/cpp/language/lifetime.html)，看临时字符串在哪个表达式结束时销毁。

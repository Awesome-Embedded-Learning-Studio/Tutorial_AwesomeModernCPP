---
title: "malloc 对字符串构造：释放了 32 字节的对象空间，怎么还漏了 257 字节"
description: "用 256 个字符对照 C 缓冲区、定位构造和 std::construct_at。只把存储还给 free 时，LeakSanitizer 报出 1 次泄漏，补上析构以后不再报告。"
chapter: 17
order: 10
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
  - "malloc 对 placement new：同一个地址上，42 和 73 中间能读什么"
cpp_standard: [17, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# malloc 对字符串构造：释放了 32 字节的对象空间，怎么还漏了 257 字节

这一篇是重读经典 C 系列的第十案，写给已经给每处 `malloc` 配好了 `free`，还在找字符串从哪儿泄漏的您。咱们在第一案里用过一个读数类 `Reading`，在同一个地址上构造了两回。类里唯一的成员是个整数，咱们给 `Reading` 写的析构函数是空的。这回咱们还是借一块存储，往里面放一个有 `256` 个字符的 `std::string`，光归还存储还够用吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/10-malloc-to-constructor/`。您在目录里执行 `./run.sh`，脚本用 GCC 16.2.1 的 C17 档编 `buffer.c`，用它的 C++20 档编 `string.cpp`。跑完正常的版本，咱们再用 `-fsyntax-only` 检查漏掉构造的分支。本机的编译器还支持 `-fsanitize=leak`，所以脚本多编了两个独立程序。等程序退出的时候，LeakSanitizer 会检查有没有分配出去却没收回的内存。

## C 版把字符放进哪块空间

```c
char* p = malloc(257);
if (!p) return 1;
memset(p, 'a', 256);
p[256] = '\0';
printf("C: bytes=257 length=%zu\n", strlen(p));
free(p);
```

咱们得到 `C: bytes=257 length=256`。您顺着 `p` 找过去，能摸到的就是字符本身，最后一格放的是结束符。这段程序只有一块需要咱们归还的缓冲区。

## C++ 版把哪个地址交给构造函数

把类型换成了 `std::string`，咱们申请的就是 `sizeof(std::string)` 个字节。下面摘的是正常路径，配套里还在构造抛异常时归还了 `raw`：

```cpp
void* raw = std::malloc(sizeof(std::string));
if (!raw) return 1;
auto* slot = static_cast<std::string*>(raw);
auto* p = ::new (raw) std::string(256, 'a');
std::printf("placement: object=%zu length=%zu capacity=%zu\n",
            sizeof *p, p->size(), p->capacity());
std::destroy_at(p);
auto* q = std::construct_at(slot, 256, 'a');
std::printf("construct_at: same=%d length=%zu\n", q == slot, q->size());
std::destroy_at(q);
std::free(raw);
```

```text
placement: object=32 length=256 capacity=256
construct_at: same=1 length=256
```

`sizeof *p` 的结果只有 `32`，您怎么把 `256` 个 `char` 都放进去呢？这里的 `raw` 装的是字符串对象，而字符缓冲区由字符串自己管理。`capacity()` 问的是不扩充缓冲区能容纳多少个字符，跟 `raw` 指向的存储有多大是两回事。

第一回咱们用定位构造把字符串放到 `raw`。`std::destroy_at(p)` 调了它的析构函数，外面的 `raw` 还在。第二回咱们把有类型的 `slot` 交给 C++20 的 `std::construct_at`，后面的实参照样传给字符串构造函数。`same=1` 说明这一回也用了指定的地址。

## 漏掉构造和漏掉析构，怎么分别查

打开 `NO_CONSTRUCTION` 后咱们把 `slot->size()` 放到类型转换之后、构造之前。脚本把 G++ 的检查结果记成了 `NO_CONSTRUCTION: accepted (not executed)`。类型转换只给了您一个指针，指向的存储里还没有字符串对象。此时调用成员函数就成了未定义行为，所以咱们没执行它。

咱们再打开 `NO_DESTRUCTION`。程序构造好了第一份字符串就直接跳过析构和第二回构造，接着执行的是 `std::free(raw)`。脚本让正常版本也跑过同样的泄漏检查，它正常退出了。缺少析构的版本则留下了下面两行，脚本过滤掉了中间的调用栈：

```text
Direct leak of 257 byte(s) in 1 object(s) allocated from:
SUMMARY: LeakSanitizer: 257 byte(s) leaked in 1 allocation(s).
```

如果您只查咱们写的 `malloc`，会发现 `free(raw)` 确实执行了。可字符串为长文本另行分配的那块空间，原本要等字符串析构的时候才会释放。咱们跳过了析构，泄漏报告里看到的才会是 `257`，而非外面那 `32`。

::: warning 别拿这两个大小当成字符串的固定布局
这些数字是咱们用上面的输入在本机的 libstdc++ 上测出来的。换成很短的字符串，实现可以把字符放进对象的内部。即便检查工具没有报告额外的分配，您也不能据此省掉对象该做的清理。
:::

## 一张表

| 咱们走到哪一步 | 字符串可以用吗 | 谁还得做清理 |
| --- | --- | --- |
| 只拿到了 `slot` | 还不能调 `size()` | 咱们负责 `free(raw)` |
| 定位构造或 `construct_at` 成功 | 可以读到长度 256 | 要让字符串析构，还要还存储 |
| `destroy_at` 返回后 | 不能再访问旧字符串 | 咱们还要 `free(raw)` 或复用存储 |
| 漏掉析构，直接 `free` | 对象的存储已释放 | 本次另有 257 字节没释放 |

## 这些差别提醒了什么

如果您只想存一行文本，咱们直接写 `std::string text(256, 'a')` 就行了。要是您写的是对象池，才需要把上面的顺序写进池子里。构造失败时能归还的只有空槽位，而构造成功后还得安排析构。咱们要查池子有没有泄漏，光数分出去和收回来的槽位可查不出这里的错误。

## 参考

- [cppreference：std::construct_at](https://en.cppreference.com/w/cpp/memory/construct_at.html)，C++20 在指定地址构造对象。
- [cppreference：std::destroy_at](https://en.cppreference.com/w/cpp/memory/destroy_at.html)，C++17 起可用来调用对象的析构函数。
- [cppreference：对象的生存期](https://en.cppreference.com/w/cpp/language/lifetime.html)，看构造之前对指针使用的限制。

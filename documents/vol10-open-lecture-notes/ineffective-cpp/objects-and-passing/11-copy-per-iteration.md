---
title: "只读一个字段，复制了整个对象：范围 for 的循环变量按值接"
description: "范围 for 里写 for (Record r : v)，r 是按值接的，每个元素都要复制一遍。咱们只读 r.id 一个 int，可 Record 带着 1000 个 int 的 vector，复制一次就是 4000 字节的堆分配加 memcpy。100 个元素复制 100 次共 400000 字节。开优化(-O2)也不会把它优化掉，复制构造有副作用。-Wall 零警告，clang-tidy 的 performance-for-range-copy 能抓。治法是循环变量写 const Record&。"
chapter: 16
order: 11
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "循环还没走完，脚下的数组换了地方:范围 for 里 push_back"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 只读一个字段，复制了整个对象：范围 for 的循环变量按值接

这一篇是 Ineffective C++ 的第十一案，写给写过范围 for 的您。Ineffective C++ 是咱们这个系列的名字，收的是看着合理却多做了活的实现，前面五篇您在系列首页都能找到。`for (Record r : v)` 的写法您也见过，咱们也可能写过，可您未必想过 `r` 每次都要复制一遍。

## 一段看起来很合理的循环

咱们要看的代码就这么几行，写它的人想遍历一遍 `v`，把每个元素的 `id` 累加起来求个和，循环变量写成 `Record r` 而不是引用，这样的写法就叫按值接，也偏偏是最顺手的写法。完整的 ineffective.cpp 在下面，注释头 8 行加一个空行咱们省了，剩下的从 `#include` 起就是全文。

```cpp
#include <cstdio>
#include <string>
#include <vector>

int copies = 0;

struct Record {
    std::string name;
    int id;
    std::vector<int> data;
    Record(const Record& o) : name(o.name), id(o.id), data(o.data) { ++copies; }
    Record(Record&&) = default;
    Record(const std::string& n, int i, int sz) : name(n), id(i), data(sz, i) {}
};

int sum_ids_by_value(const std::vector<Record>& v) {
    int s = 0;
    for (Record r : v) s += r.id;         // 按值：每个元素复制一次
    return s;
}

int sum_ids_by_ref(const std::vector<Record>& v) {
    int s = 0;
    for (const Record& r : v) s += r.id;  // 引用：零复制
    return s;
}

int main() {
    std::vector<Record> v;
    for (int i = 0; i < 100; ++i) v.emplace_back("name_" + std::to_string(i), i, 1000);

    copies = 0;
    int a = sum_ids_by_value(v);
    std::printf("by value: sum=%d copies=%d\n", a, copies);

    copies = 0;
    int b = sum_ids_by_ref(v);
    std::printf("by ref:   sum=%d copies=%d\n", b, copies);
    return 0;
}
```

配套的代码放在 `code/volumn_codes/ineffective-cpp/11-copy-per-iteration/`，里头有咱们要的 ineffective.cpp、fixed.cpp 和一个 CMakeLists.txt。您把它编译出来运行，就能看到下面这样的两行输出：

```text
by value: sum=4950 copies=100
by ref:   sum=4950 copies=0
```

求和的结果两边一样，可复制计数的差别就大了，按值接复制了 100 次，按引用接的写法就一次都没复制。咱们在 g++ 和 clang++ 的 -O0、-O2 四个配置下都运行过，`-O0` 不开优化而 `-O2` 开优化，给出的数字全都对得上。

## 按值的循环变量每轮都在复制

咱们把范围 for 的语法糖脱掉，才能看见它真实的形状。C++ 工作草案在 [stmt.ranged]/1 给了等价的展开，简化之后就是您看到的样子：

```cpp
{
    auto&& __range = v;
    for (auto __begin = begin-expr, __end = end-expr; __begin != __end; ++__begin) {
        Record r = *__begin;          // for-range-declaration = *__begin
        s += r.id;
    }
}
```

块里的 `begin-expr` 和 `end-expr` 就是咱们在 `v` 上取的 `v.begin()` 与 `v.end()`，而注释里的 `for-range-declaration` 就是咱们写的循环变量 `Record r`。

咱们对着展开看：按值的 `Record r : v`，每轮迭代对应的就是 `Record r = *__begin`，这其实是一次复制初始化，所以每轮也就得调一回复制构造函数。而 `const Record& r : v` 对应的展开是 `const Record& r = *__begin`，它也只是把引用绑到了当前元素上，复制构造函数也就不用调了。

代价咱们在 /tmp 下写了个变体来数，它重载了 operator new，把每次堆分配的次数和字节数都记下来。`operator new` 是 new 背后真正申请内存的函数，重载它就能数申请了几次。变体没进配套的目录，要紧的几行是这样的：

```cpp
// Record 与两个求和函数跟正文前面的 ineffective.cpp 一致，这里只贴数分配的要紧几行
static std::size_t g_allocs = 0;
static std::size_t g_bytes = 0;

// new 表达式背后真正申请内存的就是它，重载之后每次堆分配都记一笔
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += sz;
    if (void* p = std::malloc(sz)) return p;
    throw std::bad_alloc{};
}

int main() {
    std::vector<Record> v;
    for (int i = 0; i < 100; ++i) v.emplace_back("name_" + std::to_string(i), i, 1000);

    // 建元素的开销不算，清零之后跑按值的循环，数出来的才是循环自己的分配
    g_allocs = 0; g_bytes = 0; copies = 0;
    int a = sum_ids_by_value(v);
    std::printf("by value: sum=%d copies=%d allocs=%zu bytes=%zu\n", a, copies, g_allocs, g_bytes);
}
```

按值的写法跑出的是 `allocs=100 bytes=400000`，也就是每复制一回就分配一次 4000 字节的堆内存，100 回下来也就正好凑到了 400000，而这些字节正是 `vector<int>(1000)` 那块缓冲自身的拷贝。name 最长的 `name_99` 也才七字节，没超过 libstdc++ 的 SSO 短串优化（15 字节），所以 string 部分的复制是零分配。换成 `const Record& r` 咱们再数一遍，得到的是 `allocs=0 bytes=0`，一次分配也没有了。不开优化和开优化数出来的数字相同，优化开关并不改变分配的次数。

分配的次数没变，咱们还得看汇编才踏实。g++ 16.2.1 的 -O2 汇编里找不到独立的 `Record::Record(const Record&)` 调用，因为复制构造已经整个内联进了 `sum_ids_by_value` 的循环体。汇编里看到的循环体里，`call _Znwm` 是 operator new 的分配调用，`call memcpy` 干的是拷那 4000 字节的活，`copies` 计数器的自增也在这段里，三个动作就这么挨在了一起。不过编译器不删它是有缘故的：`copies` 的自增属于可观察的副作用，把复制优化掉就连计数一起弄没了，程序的行为也就变了，所以这段复制在 -O2 下原样活着。

## clang-tidy 能抓，-Wall 不报

这样的写法，咱们手头的工具倒是认得的。clang-tidy 的 `performance-for-range-copy` 检查就是冲着它来的：

```bash
clang-tidy --checks='-*,performance-for-range-copy' ineffective.cpp -- -std=c++17
```

咱们运行命令，报出来的警告是这样的：

```text
ineffective.cpp:27:17: warning: loop variable is copied but only used as const reference; consider making it a const reference [performance-for-range-copy]
```

它查的正是咱们前面说的情形：循环变量按值接的话每轮复制一份，代码里却只把它当 const 引用来读而不写。警告里已经给了方向，让咱们把循环变量标成 `const &`。工具报了警告也不算失败，所以这里的退出码是 0。

而编译器这边反倒安静：同样的文件加上 `-Wall -Wextra`，咱们得到的是零警告。它当然是合法的 C++，咱们在语法上也挑不出毛病，只是每轮都在多付一份没人要求的拷贝开销。

## 循环变量写 const Record&

改完的 `fixed.cpp` 要紧部分就是下面这几行，Record 的定义跟 ineffective 里的一样，注释头是 4 行的修法说明，咱们省了没贴：

```cpp
int sum_ids(const std::vector<Record>& v) {
    int s = 0;
    for (const Record& r : v) s += r.id;  // 引用：零复制
    return s;
}

int main() {
    std::vector<Record> v;
    for (int i = 0; i < 100; ++i) v.emplace_back("name_" + std::to_string(i), i, 1000);

    copies = 0;
    int a = sum_ids(v);
    std::printf("by ref: sum=%d copies=%d\n", a, copies);
    return 0;
}
```

编译的时候咱们照旧加了 `-Wall -Wextra`，一个警告的影子都没有。咱们运行它，输出的就是 `by ref: sum=4950 copies=0`，一百个元素走完了，复制计数就归了零。

按值的循环变量每轮都在复制，咱们已经用 `allocs` 数过了，fixed.cpp 输出的 `copies=0` 也是这么来的。所以咱们挑接法就好办了：只是读元素的话咱们就写 `const T&`，要改元素的话就写 `T&`，真要一份自己的副本才按值接。

## 原来的写法什么时候还能用

按值接也有它正当的位置：您真要一份能自己改、自己持有的副本，它就派上用场了。比方想把元素改了再存回容器里，按值接来的副本就改得踏实。或者要把元素 move 出来的话，也得按值接一份自己的副本才动得了手。可咱们只是想读一个字段的话，按值接就是白复制了一份，编译器也帮您省不掉这点开销。

## 参考

- [cppreference 的 range-for](https://en.cppreference.com/w/cpp/language/range-for)：讲了范围 for 的展开形式，咱们能看到循环变量按值接的时候，编译器生成了怎样的复制初始化。
- [标准里的 stmt.ranged](https://eel.is/c++draft/stmt.ranged)：管范围 for 的规则原文在这里，想知道标准怎么规定的，咱们就去读它。
- [clang-tidy 的 performance-for-range-copy](https://clang.llvm.org/extra/clang-tidy/checks/performance-for-range-copy.html)：clang-tidy 的检查项，它专找循环变量按值接的写法，接的又是复制起来代价大的类型，就报出来，咱们写代码时可以拿它来把关。

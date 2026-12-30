---
title: "从 void* 到模板容器：类型用错了怎么办，扩容失败了怎么办"
description: "用同一串整数测试 C 的 void* 容器和 C++ 的 Vec<T>。让第 5 次插入失败，看看谁来清理已经构造好的副本，原来的元素还能不能读。"
chapter: 17
order: 28
difficulty: intermediate
platform: host
reading_time_minutes: 12
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - vector
  - 模板
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "手写函数表和虚函数：从对象地址找到求面积的函数"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从 void* 到模板容器：类型用错了怎么办，扩容失败了怎么办

咱们写个动态数组，头一次申请的内存刚好够放 `0 1 2 3`。再往里放个 `4` 就放不下了，咱们得把容量翻一倍。要是申请内存的时候失败了，您再读一遍前面那 4 个数，还读得回来吗？

这一篇是重读经典 C 系列的第二十八案。重读《C专家编程》里讲声明和指针的部分时，笔者顺着这个话题自己设计了容器扩容失败的实验。咱们保留刚才的整数测试，拿 C++ 的类模板重写一遍 C 的 `void*` 容器。等咱们放进去的是 `std::string`，麻烦又多了一点。哪怕内存已经申请到了，拷贝字符串的时候也可能抛异常。

您可以在仓库根目录跑下面的脚本。笔者在 x86-64 Linux 上用 GCC 16.2.1 分别编译了 C17 和 C++17 的例子。末尾咱们故意往存字符串的容器 `t` 里放整数 `42`，脚本会核对编译器在 `t.push(42)` 这里报的错。

```bash
sh code/volumn_codes/traditional-to-modern-cpp/28-container-evolution/run.sh
```

## C 版的 vec_get 怎么知道该返回什么类型

咱们从 `vector_c.c` 里摘一段。`elem_size` 记的是一个元素占多少字节，`size` 记已经放了几个，而 `cap` 记这块内存一共放得下几个。

```c
typedef struct {
    void* data;
    size_t elem_size;
    size_t size;
    size_t cap;
} Vec;

void* vec_get(Vec* v, size_t i) {
    return i < v->size ? (char*)v->data + i * v->elem_size : NULL;
}
```

比如咱们要存 `double`，初始化的时候就得交代 `sizeof(double)`。`vec_push` 拿到了 `d` 的地址，调 `memcpy` 时用的就是前面交代的字节数。等您再调 `vec_get`，拿回来的也只有地址。

```c
Vec w;
vec_init(&w, sizeof(double));
double d = 1.5;
if (!vec_push(&w, &d)) {
    vec_free(&w);
    return EXIT_FAILURE;
}
double value = *(double*)vec_get(&w, 0);
vec_free(&w);
```

咱们把取值那一行换成下面这句。脚本给 GCC 加了 `-DWRONG_READ -Wall -Wextra -fsyntax-only`，所以咱们只看编译器的诊断，不会去运行这段写错的代码。笔者这里没收到警告。

```c
int wrong = *(int*)vec_get(&w, 0);
```

::: warning 把指针转成 int*，并没有把 1.5 转成整数
咱们用 `memcpy` 把 `double` 对象拷贝到新分配的内存里，接下来读这个值时用的有效类型就是 `double`。您却用 `int*` 去解引用，违反了 C 的有效类型规则，这个读操作的行为未定义。哪怕碰巧打印了 `0`，咱们也不能拿它当测试的预期结果。<RefLink :id="1" preview="C 草案 N1570，6.5 第 6、7 段：有效类型和允许的访问方式" />
:::

## 第 5 个数放不进去，前 4 个还能读吗

咱们回到整数的测试。您看下面这两句，要是 `realloc` 返回了空指针，咱们写完 `v->data` 再检查还来得及吗？

```c
/* 错误示例：假定原来已经放满了 4 个整数 */
v->cap *= 2;
v->data = realloc(v->data, v->cap * v->elem_size);
```

咱们申请的字节数不为零，分配失败的时候 `realloc` 会把原来的内存留着。可咱们自己把能找到它的指针改成了空指针，容量还提前写成了 8。<RefLink :id="1" preview="C 草案 N1570，7.22.3.5 第 3 段：重新分配失败时的原对象" />

笔者在 `push_with` 里多留了一个参数 `resize`。平时 `vec_push` 传进来的是 `realloc`，这样咱们做测试的时候，就能换一个直接返回空指针的函数。下面是 `push_with` 检查过输入地址以后的代码：

```c
if (v->size == v->cap) {
    size_t next = next_capacity(v->cap, v->elem_size);
    if (!next) {
        return false;
    }
    void* p = resize(v->data, next * v->elem_size);
    if (!p) {
        return false;
    }
    v->data = p;
    v->cap = next;
}
memcpy((char*)v->data + v->size * v->elem_size, elem, v->elem_size);
++v->size;
return true;
```

这里咱们得算两次乘法。您看 `next_capacity` 里的判断，元素大小为零或者原容量超过了 `SIZE_MAX / 2`，函数就用返回值 `0` 表示这回不能扩容了。那容量翻倍没问题了，乘上一个元素的字节数还会不会溢出？所以咱们还得看新容量有没有超过 `SIZE_MAX / elem_size`。要是总字节数溢出了，申请到的内存就可能比咱们以为的小。

您再看临时指针 `p`。拿到了新地址，咱们才把地址和容量一起写回去。笔者在插入第 5 个数的时候让 `refuse_resize` 返回空指针。咱们用断言检查了原地址、长度和容量，还挨个读回了 `0 1 2 3`，这才用真的 `realloc` 重试。脚本开头打印的是：

```text
resize refused: size=4 cap=4
0 1 2 3 4
```

您留意一下传给 `vec_push` 的地址。咱们传的是循环变量 `i` 的地址，指向容器外的一个完整整数。如果您想把第一个元素再放一遍，可以把它读到局部变量里再传这个变量的地址。因为一旦 `realloc` 成功了，原数组里的地址就失效了，后面的 `memcpy` 不能再拿那个地址读。

## 换成模板，哪些错误编译器查得出来

咱们在 `vector_template.cpp` 里保留了整数的测试，又加了两个字符串。您看调用方还用不用交代元素大小：

```cpp
Vec<int> v;
for (int i = 0; i < 5; ++i) {
    v.push(i);
}
Vec<std::string> s;
s.push("hello");
s.push(std::string("world"));
```

这回咱们把 `T` 写进了接口。笔者把类模板的声明简化了一下，您试着把里面的 `T` 换成 `std::string` 看看：

```cpp
template <class T>
class Vec {
public:
    void push(const T& elem);
    T& operator[](std::size_t i) { return data_[i]; }
    const T& operator[](std::size_t i) const { return data_[i]; }
    // 其余成员略
private:
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t cap_ = 0;
};
```

现在 `s.push` 要的是 `const std::string&`，而 `s[0]` 给咱们的是 `std::string&`。您不用再猜指针该往哪个类型转了。不过这个 `operator[]` 不查下标，越界与否还得您自己留意。那咱们拿 `int` 去接 `double` 的值，编译器也会报错吗？

```cpp
Vec<double> w;
w.push(1.5);
int converted = w[0];

Vec<std::string> t;
t.push(42); // 脚本只在定义 WRONG_TYPE 时编译这句
```

您看前半段，咱们按 `double` 读出 `1.5`，再把读出来的值转换成 `int`。这里截去小数部分以后的 `1` 能用 `int` 表示，所以这个转换有明确的结果。<RefLink :id="2" preview="C++17 草案 N4659，浮点数到整数的转换" /> 后半段的 `42` 没法隐式转换成 `std::string`，编译器才报了错。笔者把正常输出和末尾的报错分别摘了出来：

```text
0 1 2 3 4
hello world
double to int: 1
```

```text
error: cannot convert 'int' to 'const std::__cxx11::basic_string<char>&'
```

## 容量是 8，为什么只析构 5 个对象

如果咱们用 `new T[8]`，拿到的就是 8 个数组元素。比如您写 `new std::string[8]`，8 个空字符串就已经构造好了。咱们再往里放 5 个字符串，做的是给其中 5 个元素赋值。笔者想试一个连默认构造函数都没有的类型，这个写法就用不了了。

咱们改用 `std::allocator<T>` 申请存储，配套代码里给它起了个短名字 `Alloc`。下面的 `Traits` 是 `std::allocator_traits<Alloc>`，它把分配存储和构造对象的操作分开了。这样咱们可以一次申请 8 个位置，等有值要放了，再到指定的位置构造一个 `T`。<RefLink :id="3" preview="C++17 默认分配器申请和归还存储的条件" /><RefLink :id="4" preview="allocator_traits 的 construct 和 destroy" />

```cpp
void append(const T& elem) {
    Traits::construct(alloc_, data_ + size_, elem);
    ++size_;
}

~Vec() {
    while (size_ != 0) {
        Traits::destroy(alloc_, data_ + --size_);
    }
    if (data_) {
        Traits::deallocate(alloc_, data_, cap_);
    }
}
```

您把 `append` 和析构函数对着看。咱们只有在拷贝构造成功以后才加 `size_`，所以它正好记着有多少个对象需要析构。如果放了 5 个，咱们析构时就从下标 4 一直数到 0。归还存储时传给 `deallocate` 的却是当初申请的容量 8。

## 拷贝到一半抛异常，谁来收拾新数组

前面 `main` 里的 `v` 已经装了 5 个整数。咱们在 `test_lifetime` 里另建了一个 `Vec<Probe> v`，只放了 4 个对象，里面存的值依次是 `0 1 2 3`。用 `Probe` 是为了让咱们能指定第几次拷贝抛异常。

这回咱们直接写 `v.push(v[0])`，不用像 C 版那样另外找个变量暂存第一个元素了。原来的 4 个位置都占满了，咱们得把 4 个旧元素复制到新数组里，再拿原来的 `v[0]` 构造第 5 个。您留意一下，下面这段代码到哪一行才开始改原容器？

```cpp
void push(const T& elem) {
    if (size_ < cap_) {
        append(elem);
        return;
    }
    const auto limit = Traits::max_size(alloc_);
    if (cap_ > limit / 2 || limit < 4) {
        throw std::length_error("Vec capacity");
    }
    Vec next;
    next.cap_ = cap_ ? cap_ * 2 : 4;
    next.data_ = Traits::allocate(next.alloc_, next.cap_);
    for (std::size_t i = 0; i < size_; ++i) {
        next.append(data_[i]);
    }
    next.append(elem);

    std::swap(data_, next.data_);
    std::swap(size_, next.size_);
    std::swap(cap_, next.cap_);
}
```

咱们一直等到 `next.append(elem)` 成功了才交换两个容器的指针。前面改的是局部变量 `next` 的容量。要是 `allocate` 申请不到内存而抛出了 `std::bad_alloc`，`next` 的指针还是空的。要是复制第 3 个元素才抛异常呢？这时候 `next.size_` 恰好是 2。

咱们没有在 `push` 里写 `catch`。异常从这里传出去的时候，已经构造好的局部对象 `next` 会析构。它会逐个销毁刚拷贝好的两个对象，再归还新申请的存储。<RefLink :id="5" preview="C++17 异常传播时局部对象的析构" /> 哪怕前 4 个都拷贝完了，偏偏第 5 个才出错，咱们也还没动原来的数组，`elem` 引用的第一个元素仍然有效。

要是第 5 个也构造好了，咱们就交换指针、长度和容量。这回 `next` 离开作用域的时候，析构的恰好是原数组里的 4 个对象。您原来指向这些对象的指针和引用，到这里就不能再用了。

::: warning 为什么这里特意用了拷贝
刚才的 `v` 装的是 `Probe`，咱们换回前面装字符串的 `s` 来看。假如您又往 `s` 里放了两个字符串，调 `s.push(s[0])` 的时候就得扩容了。要是咱们把 `s[0]` 的内容移动到了新数组里，等到追加的时候才去拷贝 `s[0]`，拷贝到的就未必是原来的 `"hello"` 了。万一这次拷贝还抛了异常，咱们就算保住了旧数组，也不能保证 `s[0]` 的值没变。笔者把这个例子限定在可以拷贝构造、析构不抛异常的类型上。咱们还得保证拷贝即使失败也不改源对象，光看参数的 `const T&` 可判断不出来。只支持移动的类型不在本例的范围里。
:::

## 让第 3 次和第 5 次拷贝分别失败

咱们用配套代码里的 `Probe` 来存整数。笔者没给它写默认构造函数，倒是给它的拷贝构造函数加了个倒计时。您把 `fail_on` 设成 3，等前两次拷贝完成了，第 3 次拷贝就会抛出咱们定义的 `CopyError`。您看 `++constructed` 放在哪儿，没构造完的那一次不计数。

```cpp
Probe(const Probe& other) : value(other.value) {
    if (fail_on > 0 && --fail_on == 0) {
        throw CopyError{};
    }
    ++constructed;
}
~Probe() { ++destroyed; }
```

咱们在 `try_failure` 里捕获了异常以后，除了核对长度、容量和首元素地址，还得看看每个元素的值变了没有。`live` 记的是还活着的对象数，`cleaned` 只统计这次插入失败时析构了几个对象。您可以对照脚本后半段的输出：

```text
copy #3 failed: size=4 cap=4 live=4 cleaned=2
copy #5 failed: size=4 cap=4 live=4 cleaned=4
retry: size=5 cap=8 live=5 values: 0 1 2 3 0
copy #1 failed: size=5 cap=8 live=5 cleaned=0
constructed=19 destroyed=19 live=0
```

您看重试成功后的那一行，末尾多出来的 `0` 就是从 `v[0]` 拷贝来的。咱们还有 3 个空位，笔者又让紧接着的那次拷贝失败，特意走了一遍不用扩容的 `append`。这次连一个新的对象都没构造完，所以 `cleaned` 是 0，长度也停在了 5。

最后怎么会构造了 19 次？咱们开始时调了 4 次 `v.push(Probe(i))`，临时对象和容器里的副本各 4 个。扩容失败的两回分别构造了 2 个和 4 个副本，成功那一回又构造了 5 个。您把它们加起来刚好是 19。

不过光数析构次数，咱们还查不出有没有忘记归还那块空内存。您可以在支持地址和泄漏检查的 Linux 环境里再跑一遍。笔者这次没有收到内存泄漏报告。

```bash
sh code/volumn_codes/traditional-to-modern-cpp/28-container-evolution/run.sh --sanitize
```

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="WG14" title="N1570，6.5 Expressions 与 7.22.3.5 The realloc function" url="https://www.sigbus.info/n1570" quotes="If memory for the new object cannot be allocated, the old object is not deallocated and its value is unchanged." />
  <ReferenceItem :id="2" author="WG21" title="N4659，Floating-integral conversions" url="https://timsong-cpp.github.io/cppwp/n4659/conv.fpint" />
  <ReferenceItem :id="3" author="WG21" title="N4659，The default allocator" url="https://timsong-cpp.github.io/cppwp/n4659/default.allocator" />
  <ReferenceItem :id="4" author="WG21" title="N4659，Allocator traits static member functions" url="https://timsong-cpp.github.io/cppwp/n4659/allocator.traits.members" />
  <ReferenceItem :id="5" author="WG21" title="N4659，Constructors and destructors" url="https://timsong-cpp.github.io/cppwp/n4659/except.ctor" quotes="The destructor is invoked for each automatic object of class type constructed, but not yet destroyed, since the try block was entered." />
</ReferenceCard>

---
title: "auto 和 decltype 怎么推导：从常量引用到位代理的四个实验"
description: "按值推导的 auto 丢掉引用和顶层 const。用十个 static_assert 对照名字与表达式的类型，再改 v[0] 看代理和 bool 副本的差别，最后用 decltype(auto) 返回容器元素的引用。"
chapter: 17
order: 21
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
  - vector
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "对 const 对象调 std::move，走的是复制构造"
cpp_standard: [11, 14, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# auto 和 decltype 怎么推导：从常量引用到位代理的四个实验

这一篇是重读经典 C 系列的第二十一案。您用 C++11 写过 `auto` 的话，咱们拿一个常量试试：用它初始化一个 `auto` 变量，咱们能改这个变量吗？换成 `decltype` 又怎样？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/21-auto-decltype-rules/`，四个 `.cpp` 文件各装了一个点，`run.sh` 把四个文件各编了一遍跑了一遍。用的是 GCC 16.2.1，`-std=c++17`。咱们把猜的类型写进 `static_assert`，猜错了就编不过。

## 实验一：按值推导时丢了什么

实验一的代码在 `d01_auto_strips.cpp` 里，咱们来看：

```cpp
const int cx = 2;
const int& crx = cx;

auto a1 = cx;     // int
auto a2 = crx;    // int
auto& a3 = crx;   // const int&
auto* a4 = &cx;   // const int*

static_assert(std::is_same_v<decltype(a1), int>);
static_assert(std::is_same_v<decltype(a2), int>);
static_assert(std::is_same_v<decltype(a3), const int&>);
static_assert(std::is_same_v<decltype(a4), const int*>);
```

`auto a1 = cx` 推成了 `int`，`const` 丢了。`auto a2 = crx` 推成了 `int`，引用丢了，`const` 也丢了。咱们按值拿到的是各自独立的副本，改副本就影响不到原来的常量了。

`auto& a3 = crx` 推成了 `const int&`，咱们加上 `&`，引用就留下来了，`const` 是底层 `const`（指向的东西 `const`），所以也留下来了。`auto* a4 = &cx` 推成了 `const int*`，道理是一样的。

咱们说的顶层 `const`，限定的是变量本身。比如 `int* const` 限制了指针本身，您不能让它改指别处。而 `const int*` 限制的是通过指针能做的操作，您不能通过它修改所指的整数。按值推导时咱们只去掉前一种写法里的 `const`。

## 实验二：decltype 看的是名字还是表达式

咱们接着看 `d02_decltype_keeps.cpp`。下面只摘了部分声明和断言，`x` 是配套文件在前面定义好的 `int` 变量。

```cpp
const int cx = 2;
const int& crx = cx;

decltype(cx) d1 = 0;         // const int
decltype(crx) d2 = x;        // const int&
decltype((cx)) d3 = cx;      // const int&
decltype(auto) d4 = (cx);    // const int&

static_assert(std::is_same_v<decltype(d1), const int>);
static_assert(std::is_same_v<decltype(d2), const int&>);
static_assert(std::is_same_v<decltype(d3), const int&>);
static_assert(std::is_same_v<decltype(d4), const int&>);
```

咱们把 `decltype(cx)` 和 `decltype(crx)` 放在一起看。这里给 `decltype` 的都是没加括号的变量名，编译器就按变量声明的类型来。`cx` 声明成了 `const int`，`crx` 声明成了 `const int&`，所以引用也保留了下来。

咱们再给 `cx` 添一对括号，`decltype((cx))` 就得按表达式的值类别推了。`(cx)` 仍然是指向同一个常量的左值，所以得到的是 `const int&`。您在这个实验的输出里能看到 `(expr) is lvalue`，这句话只适用于这里的例子。括号本身可没有把表达式变成左值的作用。

咱们拿类型为 `T` 的表达式来对照，左值给出的是 `T&`。将亡值也指向一个具体的对象，不过您可以把它当成可移走资源的对象来用。比如咱们对一个普通变量调用 `std::move`，得到的表达式就属于将亡值，`decltype` 给出的是 `T&&`。而像整数字面量这样的纯右值，得到的就是 `T`。

`decltype(auto)` 是 C++14 的，咱们用 `decltype` 的规则来推 `auto`，所以 `d4` 推成了 `const int&`。

## 实验三：auto 的 proxy 陷阱

可咱们按值拿到的副本就一定跟原来的元素没关系了吗？您试试 `d03_auto_proxy_trap.cpp`：

```cpp
std::vector<bool> v{true, false};

auto b = v[0];        // std::vector<bool>::reference，不是 bool
bool c = v[0];        // bool

static_assert(!std::is_same_v<decltype(b), bool>);
static_assert(std::is_same_v<decltype(c), bool>);

v[0] = false;
std::printf("after v[0]=false: auto b=%d, bool c=%d\n", static_cast<bool>(b), c);
```

咱们截取输出的后半句：`auto b=0, bool c=1`。对这个可写的容器，`v[0]` 返回的是 `std::vector<bool>::reference`。咱们管它叫位代理，因为它能替您读写容器里的某一位。

`auto b = v[0]` 拿到的位代理仍能访问原来的 `v[0]`，所以咱们改 `v[0]`，再通过它读到的值也变了。`bool c = v[0]` 在初始化的时候就把值转成了 `bool`，所以 `c` 还留着原来的值。

从 C++11 开始咱们就能用 `auto` 推导变量类型了。可代理能转成 `bool` 的意思是您可以要求转换，按值推导本身并不会替您做转换。要留下当时的值，您也可以写 `auto b = static_cast<bool>(v[0])`。

## 实验四：返回类型

要是咱们把取下标的操作放进函数里，调用方还能改容器里的元素吗？咱们试试 `d04_decltype_auto_return.cpp`：

```cpp
std::vector<int> g{1, 2, 3};

auto get_auto(size_t i) { return g[i]; }              // 返回 int 拷贝
decltype(auto) get_decltype(size_t i) { return g[i]; } // 返回 int&

int main() {
    get_decltype(0) = 100;              // 改的是 g[0]
    int copy = get_auto(1);             // 拷贝出来
    copy = 200;                         // g[1] 不变
    // get_auto(1) = 200;               // 编不过:lvalue required as left operand of assignment
    std::printf("g = {%d, %d, %d}, copy=%d\n", g[0], g[1], g[2], copy);
}
```

咱们跑一遍，输出的是 `g = {100, 2, 3}, copy=200`。`get_auto` 返回的是 `int` 拷贝，`get_decltype` 返回的是 `int&`，`get_decltype(0) = 100` 改的是 `g[0]`。您把配套代码里的 `get_auto(1) = 200` 取消注释再编译，就能看到 GCC 的 `lvalue required`，因为内置赋值要求左边是可修改的左值。

这里咱们返回的引用指向全局容器里的元素。要是把容器改成了函数里的普通局部变量，函数一返回它就销毁了，引用也就悬空了。您在标准库里也能看到保留引用的接口，不过写法各有不同：[元组的 `std::get`](https://eel.is/c++draft/tuple.elem) 有直接声明返回引用的重载，而 [`std::invoke`](https://eel.is/c++draft/func.invoke) 用的是 `invoke_result_t`。

## 一张表

```text
写法               cx(const int)   crx(const int&)   (cx)
auto               int             int               int
auto&              const int&      const int&        const int&
decltype           const int       const int&        const int&
decltype(auto)     const int       const int&        const int&
```

咱们按列看，表头放的是拿来推导的名字或表达式。您把 `cx` 换成 `(cx)`，按值拿副本的结果没变，可 `decltype` 那一行多了个引用。

## 这些差别提醒了什么

读到 `auto x = expr` 的时候，咱们可以看看等号右边给了什么。拿常量的引用来初始化，咱们得到的是去掉顶层 `const` 的副本。可要是表达式给的是代理，咱们拷贝的也就是代理。

声明局部变量的时候，咱们要引用就写 `auto&`，而要 `const` 引用就写 `const auto&`。轮到函数的返回值，您可以对照刚才取下标的两个函数。要让调用方改动原来的元素，咱们这里用 `decltype(auto)` 保留了下标表达式给出的引用。

## 参考

- [auto](https://en.cppreference.com/w/cpp/language/auto) 给出了占位类型的推导规则，注意 `auto` 和 `auto&` 的区别。
- [decltype](https://en.cppreference.com/w/cpp/language/decltype) 区分了不加括号的名字、成员访问和其他表达式。
- [位代理的读写](https://en.cppreference.com/w/cpp/container/vector_bool/reference) 解释了代理怎样读取容器里的位。

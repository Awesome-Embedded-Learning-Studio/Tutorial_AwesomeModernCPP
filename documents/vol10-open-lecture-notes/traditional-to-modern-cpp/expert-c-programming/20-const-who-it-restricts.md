---
title: "const 限制谁：从指针到成员函数，十个点，六个编不过"
description: "const 在一行里出现的位置不同，限制的对象不同。const 在 * 左边限制指向的东西，在 * 右边限制指针本身，const int 和 int const 是一个意思。const 引用不能改绑的对象。const 成员函数限制 this，不能改成员，不能调非 const 成员函数。const 对象只能调 const 成员函数。咱们给每个点写一个小例子，十个里面六个编不过、四个当对照，诊断只有五句不一样，有两处撞成同一句，看诊断就知道 const 限制了谁。"
chapter: 17
order: 20
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "对 const 对象调 std::move，走的是复制构造"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# const 限制谁：从指针到成员函数，十个点，六个编不过

这一篇是重读经典 C 系列的第二十案，写过 C、可每次写 `const` 都得想一下它管谁的您可能感兴趣。`const` 是 C 和 C++ 里最位置敏感的关键字，同一个词放在不同的地方，限制的对象不一样。咱们给每个点写一个小例子，十个里头六个编不过、四个当对照，看编译器怎么报。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/20-const-who-it-restricts/`，咱们写了四个 `.c` 加六个 `.cpp`，一共十个文件各装了一个点，`run.sh` 帮咱们把每个文件编一遍，记编过还是编不过，编不过的贴第一句诊断。用的编译器是 GCC 16.2.1，C 用的是 `-std=c17`，C++ 用的是 `-std=c++17`。诊断表咱们直接贴：

```text
c01_ptr_to_const.c                   ERROR: assignment of read-only location '*p'
c02_ptr_to_const_reassign.c          ok
c03_const_ptr.c                      ok
c04_const_ptr_reassign.c             ERROR: assignment of read-only variable 'p'
c05_const_ref_assign.cpp             ERROR: assignment of read-only reference 'r'
c06_const_obj_call_const.cpp         ok
c07_const_obj_call_nonconst.cpp      ERROR: passing 'const W' as 'this' argument discards qualifiers [-fpermissive]
c08_const_method_modifies.cpp        ERROR: increment of member 'W::c' in read-only object
c09_const_method_calls_nonconst.cpp  ERROR: passing 'const W' as 'this' argument discards qualifiers [-fpermissive]
c10_int_const_same.cpp               ok
```

十个例子咱们贴在上面了，六个编不过，四个编过了。六个编不过的点，诊断其实只有五句不一样，`c07` 和 `c09` 编出来的是同一句，每句都在说谁被限制了。

## 指针：const 在 * 的哪一边

```c
const int* p1 = &x;       // const 在 * 左边
int const* p1b = &x;      // const 在 * 左边，换个写法
int* const p2 = &x;       // const 在 * 右边
const int* const p3 = &x; // 两边都有
```

`c01` 的写法是 `const int* p = &x; *p = 10;`，咱们一编就编不过，诊断写的是 `assignment of read-only location '*p'`。`const` 在 `*` 的左边，限制的是指向的东西，报错里的 `*p` 正是它。`c02` 用的声明和 `c01` 一模一样，咱们改成 `p = &y;`，编过了，不过 `p` 本身不是 `const`，所以能改指向。

`c03` 的写法是 `int* const p = &x; *p = 10;`，咱们编一下，编过了，`const` 在 `*` 的右边，限制的是指针本身，`*p` 还是能改的。`c04` 的声明和 `c03` 相同，咱们改成 `p = &y;`，这回编不过，诊断写的是 `assignment of read-only variable 'p'`，诊断说的 `p` 正是右边那个被限制的指针本身。

咱们这么读：`const` 修饰它左边的东西（如果有），否则修饰右边的东西。`const int*` 的意思是 `const` 修饰 `int`，指向的东西只读。`int* const` 的意思是 `const` 修饰 `*`，指针是只读的。`c10` 验了 `const int*` 和 `int const*` 是同一个类型，`static_assert(std::is_same_v<const int*, int const*>)` 编过了。`static_assert` 是编译期就查的断言，要是咱们写的两个类型不是同一个，咱们连编译都过不去。这里它编过了，所以它们就是同一个类型。

`c05` 是 C++ 的引用：`const int& r = x; r = 10;`，这一句编不过，编译器报的是 `assignment of read-only reference 'r'`。咱们回头对照一下规则：`const` 引用不能通过 `r` 改它绑着的 `x`，诊断拦的就是这一次赋值，其实和 `const int*` 限制指向的东西是一回事。

## 成员函数：const 限制 this

`c06` 是咱们从 const 对象调 const 成员函数的例子：

```cpp
struct W { int get() const { return 0; } };
```

`get` 后面的 `const` 表示它是 const 成员函数，把 `this` 变成了 `const W*`。`c06` 的 `w` 咱们声明成 `const W w`，调 `w.get()` 编过了，`get` 收的正是这个 `const W*`。

`c07` 是咱们调非 const 成员函数的例子：

```cpp
struct W { void set(int) {} };
```

`c07` 的 `w` 咱们照样声明成 `const W w`，调 `w.set(1)` 就编不过了，诊断写的是 `passing 'const W' as 'this' argument discards qualifiers [-fpermissive]`。`set` 要的是 `W*`（非 const 的 `this`），而 `const W` 传给 `set` 就得把 `const` 扔掉，所以编译器不答应。

`c08` 是咱们在 const 成员函数里改成员的例子：

```cpp
struct W { int c = 0; int get() const { ++c; return c; } };
```

编一下就编不过，诊断写的是 `increment of member 'W::c' in read-only object`。而 `get` 是 const 成员函数，所以 `this` 是 `const W*`，`c` 的类型成了 `const int`，咱们写 `++c`，改的就是只读对象。

`c09` 是咱们接着看的例子，const 成员函数里调了非 const 成员函数：

```cpp
struct W { void f() {} int get() const { f(); return 0; } };
```

编不过，咱们看到的诊断和 `c07` 的一样，写的是：

```text
passing 'const W' as 'this' argument discards qualifiers [-fpermissive]
```

咱们看 `get`：它的 `this` 是 `const W*`，`f()` 要的是 `W*`，所以传不过去。

## 一张表

```text
写法                  限制谁            改它编不过          改别的编过
const int* p          *p(指向的)        *p = 10            p = &y
int* const p          p(指针本身)       p = &y             *p = 10
const int& r          r(绑的对象)       r = 10
const 成员函数         this             ++c; f();
const 对象            对象              w.set(1)           w.get()
```

表里的一行是一种写法，咱们读它的办法是找 `const` 修饰什么：`const` 在类型前面修饰类型（指向的东西只读），在 `*` 后面修饰的是指针（指针只读），在函数后面修饰的是 `this`（成员只读），在对象声明里修饰的是对象（只能调 const 成员函数）。

## 这些差别提醒了什么

咱们读老代码的时候，看到的 `char* p` 和 `const char* p` 是两个类型，`"hello"` 其实是 `const char*`。把它赋给 `char*` 的话，咱们在 C 里默认是编过的，连一条警告都没给咱们，开了 `-Wwrite-strings` 它才警告。在 C++ 里这个转换从 C++11 起就算非法了，不过默认给咱们一条 `-Wwrite-strings` 警告、照样能编过，加了 `-pedantic-errors` 才拦成 error。读者看到函数参数写着 `const std::string&`，说的是函数不改这个字符串，调用方也就放心传了。咱们看到成员函数后面带着 `const`，说的是这个函数不改对象，所以 `const` 对象也能调。

写新代码的时候，咱们能加 `const` 就加。局部变量加了编译器帮咱们抓误改，函数参数加了调用方知道咱们不会改，成员函数加了 `const` 对象能用。`const` 是咱们许下的承诺，编译器替咱们验承诺。

## 参考

- [const](https://en.cppreference.com/w/cpp/language/cv) 讲的是 cv 限定符本身，`*` 左右怎么读是惯例，页面没写，本案那张表补上。
- [const member function](https://en.cppreference.com/w/cpp/language/member_functions#Member_functions_with_cv-qualifiers) 讲的是 const 成员函数把 `this` 变成 `const T*`，`c08` 和 `c09` 从这儿来。

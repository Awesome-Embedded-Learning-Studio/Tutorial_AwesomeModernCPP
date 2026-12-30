---
title: "《C专家编程》:从声明读到运行环境"
sidebar_order: 2
---

# 《C专家编程》:从声明读到运行环境

从 `char *(*(*a[5])())(char*)` 这样的声明读起，咱们再看看对象在内存里占了多少字节，函数名到了目标文件里又变成了什么。下面的实验沿用《C专家编程》提出的问题，也有些是顺着这些问题写的现代 C++ 对照。配套代码在仓库的 `code/volumn_codes/traditional-to-modern-cpp/` 目录下。

- [同一份源码，交给 C 和 C++ 两个编译器](16-same-source-two-compilers.md)
- [同一段 K&R 老程序，交给五个 C 标准档：谁删了什么，谁换了意思](17-c-standard-evolution.md)
- [同一个 Counter，四个年代的写法：从结构体加函数指针到 spaceship 和 concepts](18-class-design-evolution.md)
- [`char *(*(*a[5])())(char*)` 怎么读：螺旋规则和 using 别名](19-function-pointer-alias.md)
- [const 限制谁：从指针到成员函数，十个点，六个编不过](20-const-who-it-restricts.md)
- [auto 和 decltype 怎么推导：从常量引用到位代理的四个实验](21-auto-decltype-rules.md)
- [同样的成员换个顺序，sizeof 从 12 变 8：结构体布局、对象表示和对齐](22-struct-layout-vs-object.md)
- [把 float 的位读出来：联合体、memcpy、bit_cast 和指针强转，四条路各自的 condition](23-union-memcpy-bitcast.md)
- [在一块原始内存上构造两次对象：placement new、生存期和 std::launder](24-placement-new-lifetime.md)
- [成员函数的 this 在哪：和 C 的 self 指针一样传进 rdi](25-this-passing.md)
- [longjmp 跳过了析构，throw 没有：跨作用域清理的两条路](26-longjmp-vs-exception.md)
- [手写函数表和虚函数：从对象地址找到求面积的函数](27-function-table-vs-virtual.md)
- [从 void* 到模板容器：类型用错了怎么办，扩容失败了怎么办](28-container-evolution.md)
- [给容器加 begin 和 end，为什么这回能排序了](29-container-iterators-concepts.md)
- [把 C 和 C++ 编成 .o：三个符号和六个符号是怎么数的](30-object-file-c-vs-cpp.md)
- [两个 .cpp 都用了同一个模板，链接后剩几份：弱符号和 extern template](31-template-instantiation-linking.md)
- [C 库编出 math_add，C++ 找 _Z8math_addii：extern C 解决的是符号名对不上](32-extern-c-mixed-language.md)
- [库的 Widget 加了一个 int，旧调用方越界写入：ABI 兼容看什么](33-abi-layout-change.md)
- [给 C++ 库设计 C 接口：不透明句柄、create 配 destroy、错误走返回码](34-c-api-design.md)

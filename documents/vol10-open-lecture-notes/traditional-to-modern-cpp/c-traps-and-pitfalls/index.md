---
title: "《C陷阱与缺陷》:老问题在今天还成立吗？"
sidebar_order: 3
---

# 《C陷阱与缺陷》:老问题在今天还成立吗？

同一行老代码，换了编译器就少了一句警告，您怎么知道是语言规则变了，还是编译器没报？咱们从 `a+++b` 的切法读起，拿 C 和 C++ 对照着试，再换标准、目标平台和输入值，把实际输出和语言规定分开看。配套代码都在仓库的 `code/volumn_codes/traditional-to-modern-cpp/` 目录下，您可以在每个实验的目录里执行 `./run.sh`。

- [词法切分对表达式分组：a+++b 得到 9，少一对括号让 1 变成 0](35-lexer-precedence-traps.md)
- [指针对普通变量：同一行声明的 a 占 8 字节，b 只占 4 字节](36-misread-declarations.md)
- [= 号对花括号：3.7 截成 3 放行，int b{3.7} 当场拦下](37-init-vs-brace-init.md)
- [小整数对运算结果：1 字节的两个数相乘，积是 4 字节的 int](38-integer-promotion-types.md)
- [内置比较对 std::cmp_less：同一个负数，4 组输入里有 2 组改了答案](39-signed-unsigned-cmp.md)
- [整数溢出对窄化：同样多了 1，UBSan 只报了加法](40-overflow-vs-narrowing.md)
- [从左结合对调用顺序：2 个实参，GCC 打出 GF，Clang 打出 FG](41-associativity-evaluation-order.md)
- [C 的序列点对 C++17 的赋值：i 回到 1，写入的却是下标 2](42-sequence-point-to-sequencing.md)
- [标准规定对编译诊断：5 个表达式换 4 档，Clang 只撤掉 2 行警告](43-evaluation-rules-by-standard.md)
- [平方宏对函数：答案都是 25，采样却从 1 次变成了 2 次](44-macro-double-eval.md)
- [宏常量对 constexpr 和 consteval：数组从 10 扩到 20，运行时参数传不过去](45-macro-constexpr-consteval.md)
- [条件编译对 if constexpr：分支写成 false，3 个文件仍然报错](46-ifdef-to-if-constexpr.md)
- [32 位目标对 64 位目标：long 从 4 字节变成 8，int 仍是 4](47-platform-int-width-char-sign.md)
- [手写移位对 std::byteswap：3 种写法都生成相同的 4 字节](48-endian-hand-vs-std.md)
- [返回码和 errno 对异常和 expected：4 个接口都报 2，输出参数还留着 99](49-error-reporting-four-ways.md)

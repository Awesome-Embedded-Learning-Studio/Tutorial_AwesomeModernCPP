---
title: "日志关着，参数还是算了三千次：函数参数在调用之前求值"
description: "一个可以关的调试日志，级别设到 info 时 log_debug 里面先查级别，关着就 return。可参数是普通函数参数，C++ 规定实参在调用之前全部求值，format_pair(expensive(i), expensive(i + 1)) 在进函数之前就跑完了。1000 次循环，expensive 调了 2000 次，format_pair 调了 1000 次。-O0 和 -O2 一样，优化器不肯把 to_string 当纯函数消掉。治法是把判断挪到调用点，用宏包一层。"
chapter: 16
order: 5
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "缓存命中了，为什么还在加载数据:try_emplace 的第二个参数"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 日志关着，参数还是算了三千次：函数参数在调用之前求值

这一篇是 Ineffective C++ 的第五案，写给在项目里写过日志函数的您。您手边有 g++ 就能跟着数。前两案数的是 try_emplace 和 reserve 多做的活，这一案数的是一行关着的日志。

## 一段看起来很合理的日志

咱们要看的代码长这样。写它的人想要一个能关掉的 debug 日志，级别提到 info 的时候，`log_debug` 一进来就把级别查了一遍，关着的时候就 return，打出来的日志一行也没有，而开销看起来也是零。ineffective.cpp 开头的 11 行注释咱们省了没贴，里头把正文的核心判断提前写了出来，您要是不想提前看到答案就别翻。

```cpp
#include <cstdio>
#include <cstdlib>
#include <string>

int g_level = 1;  // 0=debug 开着，1=info(debug 关着)

int expensive_calls = 0;
int expensive(int x) {
    ++expensive_calls;
    return x * 2;
}

int format_calls = 0;
std::string format_pair(int a, int b) {
    ++format_calls;
    return std::to_string(a) + "," + std::to_string(b);
}

void log_debug(const std::string& msg) {
    if (g_level > 0) return;                  // 级别关着，直接走
    std::printf("[debug] %s\n", msg.c_str());
}

int main(int argc, char** argv) {
    g_level = argc > 1 ? std::atoi(argv[1]) : 1;
    for (int i = 0; i < 1000; ++i) {
        log_debug(format_pair(expensive(i), expensive(i + 1)));
    }
    std::printf("expensive called %d times, format called %d times\n", expensive_calls, format_calls);
    return 0;
}
```

配套的代码放在 `code/volumn_codes/ineffective-cpp/05-log-args-evaluated-when-disabled/` 里，您能找到 `ineffective.cpp`、`fixed.cpp` 和一份 `CMakeLists.txt`。咱们按默认的级别 1 跑一遍，debug 是关着的，退出码也落在了 0，输出就这么一行 `expensive called 2000 times, format called 1000 times`。数一数就清楚了：1000 次循环里调了 2000 次 `expensive`、1000 次 `format_pair`，也申请了 1000 个临时 string，可这些活全干完了，打出来的日志一行也没有。

## 参数是在调用之前求值的

咱们回到语言本身找根子。C++ 工作草案里有一句现成的注，原文是这么写的，`All side effects of argument evaluations are sequenced before the function is entered (see [intro.execution]).`，翻成白话就是：实参求值时带的那些副作用，全都赶在进函数之前就发生了。这里的副作用，指求值时顺带干的那些活，比如顺手打了一行、把计数加了上去。所以毛病就出在这儿了，函数体里那行级别判断 `if (g_level > 0) return` 能管住的只有打不打日志这件事，而实参的求值发生在进函数之前，它想拦的时候也拦不着。参数在还没进门的时候，就已经都算完了。

`./ineffective 0` 也跑了一遍，这回日志是开着的，您看，1000 行 `[debug] x,y` 就全打出来了，可最后一行打出来的计数，跟日志关着的时候还是同一个数。所以日志开了也好，关了也好，变的只是那 1000 行打不打出来。

## -O2 也救不了

那会不会是优化器替咱们把参数省了？-O2 就是开优化的编译档，咱们把前面的日志代码交给它再编一遍，g++ 16.2.1 给出的汇编就换了模样：它把 `expensive` 整个内联进了循环，循环体里跟计数有关的就是一条 `addl $2, expensive_calls(%rip)`，乘 2 吸进了步进的 `addl $2, %ebx`，原来的 `call expensive` 没了，不过副作用还在，所以计数器照样往上走。`format_pair` 倒是没被内联，待在循环里的还是 `call _Z11format_pairB5cxx11ii`，1000 次循环就真的调用 1000 次，`log_debug` 也被内联了，级别的判断直接挪进了 main。咱们拿 objdump 数了一遍 `call` 指令，-O0 是关优化的编译档，它的汇编里 `expensive` 占了 2 处，`format_pair` 占了 1 处，`log_debug` 占了 1 处，再用同一套数法过一遍 -O2 的汇编，`expensive` 的调用就成了 0 处，`log_debug` 的也成了 0 处，只有 `format_pair` 的那 1 处留了下来。

光看带计数器的版本还不够，咱们做了两版变体，把 `expensive` 和 `format_pair` 改成不碰计数器的纯函数，看看 -O2 能不能把整个调用也给咱们消掉。变体一照原版的样子从 argv 读级别，GCC 16.2.1 真的把 `expensive` 里的纯计算消掉了，可 `format_pair` 的 1000 次 `call` 还是原封不动地留着，配对的 `operator delete` 也没少。而变体二走得更远，把 `g_level` 改成了 `static int`，而 `static` 让编译器能证明日志在这个 .cpp 文件里永远关着，`log_debug` 的日志分支就给删了个干净，打日志的 `printf` 整条删了，main 末尾报 done 的那个 `printf` 倒是还在，编成了 `puts`，可 `format_pair` 的 `call` 和配对的 `operator delete` 依然留在循环里，1000 次循环还是实打实地跑了。所以您看，编译器把日志永远关着这件事都证明了，1000 次 string 的构造加析构它还是不替咱们省，而 `std::to_string` 会不会分配内存得看结果多长，咱们这案的结果短，走的是 SSO，咱们实测它压根没去堆上申请，可编译器证明不了这一点，它看着一个可能碰内存的库函数，就不肯把它当纯函数了。它只删它证明得了不碰内存的纯计算。

您换成 clang++ -O2 再编一遍，数出来的计数跟 g++ 的结果还是一致。

## 把判断放到调用之前

优化器不肯替咱们省的工夫，咱们就自己省：把级别的判断塞进宏的展开体里，参数也就跟着进了条件。宏里调的 `log_debug_impl` 就是原来那个 `log_debug`，改了名，真正打日志的还是它。

```cpp
#define LOG_DEBUG(expr) do { if (g_level == 0) log_debug_impl(expr); } while (0)

int main(int argc, char** argv) {
    g_level = argc > 1 ? std::atoi(argv[1]) : 1;
    for (int i = 0; i < 1000; ++i) {
        LOG_DEBUG(format_pair(expensive(i), expensive(i + 1)));
    }
    std::printf("expensive called %d times, format called %d times\n", expensive_calls, format_calls);
    return 0;
}
```

不过宏展开之后长什么样，`g++ -E` 一跑就出来了，您看到的就是下面这一行：

`do { if (g_level == 0) log_debug_impl(format_pair(expensive(i), expensive(i + 1))); } while (0);` 宏的名字在这一行里就不见了，剩下的就是一段普通的 C++ 代码，您拿它跟源码对着看就能对上。

参数 `format_pair(expensive(i), expensive(i + 1))` 整个写进了 `if` 的条件里面，只要级别是关着的，咱们传进去的参数就压根不求值，格式化自然也就不会发生了。咱们把程序跑了一遍，打出来的输出就是 `expensive called 0 times, format called 0 times`，程序的退出码也是 0。优化档换到 `-O2` 的时候，您看到的输出也没有变过，所以省下的这部分开销，靠的是咱们写在源码里的判断，跟优化器其实没什么关系。

当然，宏也有它自己的麻烦。宏的名字不进作用域，参数写的时候还得自己加上括号，调试的时候单步走进展开体，咱们也看不见中间变量，可 C++ 的日志库偏偏几乎都选了宏。这里面的道理，咱们对比一下函数和宏就明白了，普通函数的参数在进来之前就得求值，宏不过是文本替换，判断就能长在调用点的展开体里，级别关着的时候，参数也一起省掉了。spdlog 走的也是同一个路子，级别不够格的时候，咱们要的格式化就根本不会跑。

## 原来的写法什么时候还能用

咱们再回头看原来的写法，它其实没有错，宏省的只是白算的那部分代价。您传给日志调用的参数要是个字面量或者廉价的表达式，您传一个现成的 `std::string` 变量、一个短到落在 SSO 里的字面量进去都算。咱们说的 SSO 是短字符串优化，短到十几个字节以内的 string 会直接存在对象自己身上，不用去堆上申请了，它们的求值本身就便宜，白算的代价可以忽略，这样的调用保持原来的写法就够了。可参数里要是有了函数调用、字符串拼接或者内存分配，求值就真的要花时间了，日志关掉的话，这些工夫就全白花了，所以只有这样的参数才值得交给宏。咱们拿一个参数的时候，看的就是它的求值要花多少工夫。

## 参考

- [cppreference 的 evaluation order](https://en.cppreference.com/w/cpp/language/eval_order)，讲了 C++ 里表达式求值顺序的规则，参数跟副作用按什么顺序算才安全，页面里也说了。
- [C++ 标准草案的 expr.call 一节](https://eel.is/c++draft/expr.call)，是标准里管函数调用的那一节，参数求值的规定就写在里面，想看原文的您可以翻到这里。
- [spdlog 的日志宏说明](https://github.com/gabime/spdlog/wiki/QuickStart)，是 spdlog 官方 wiki 的快速入门，日志宏的基本用法跟日志级别的控制都写在里面。

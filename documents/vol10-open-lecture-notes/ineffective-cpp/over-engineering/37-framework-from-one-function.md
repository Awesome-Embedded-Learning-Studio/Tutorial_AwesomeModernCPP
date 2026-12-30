---
title: "从 parse_csv 到解析框架：调用方到底用到了哪些选项？"
description: "假设一个按分隔符切行的函数，三年间陆续加了配置、监听器和上下文。按案例设定，解析有 12 个调用方，指定分隔符的有 2 个，登记监听器的有 0 个，使用错误列表的有 1 个。给两份头文件去掉整行注释，留下 52 行和 14 行。能凭调用方的数量推算出多少代码从未执行吗？"
chapter: 16
order: 37
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "文档类预留了三种扩展点，打印一行文本用到了哪几种？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从 parse_csv 到解析框架：调用方到底用到了哪些选项？

咱们只想把一行文本按逗号分成几个字段。原来调用 `parse_csv(line)` 就够了，后来得从 `Parser` 的构造函数读起。假如这套接口是三年间一点点加出来的，您会从哪里查出哪些配置还在用？

## 切一行文本要传哪些参数

配套代码放在了 `code/volumn_codes/ineffective-cpp/37-framework-from-one-function/`。咱们把两版分别放在 `framework/` 和 `function/`。您在 `framework/parse.h` 里找找，解析循环读了 `ParseOptions` 的哪些成员。下面摘的是头文件里的定义，开头的 8 行注释略去：

```cpp
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct ParseOptions {
    char delim = ',';
    char quote = '"';
    bool allow_escape = false;
    bool trim_spaces = false;
    int max_fields = 0;
};

struct ParseListener {
    virtual ~ParseListener() = default;
    virtual void on_progress(size_t) {}
    virtual void on_field(size_t, const std::string&) {}
};

struct ParseContext {
    std::shared_ptr<ParseListener> listener;
    std::vector<std::string> errors;
    std::map<std::string, std::vector<std::string>> cache;
    int threads = 1;
};

class Parser {
public:
    explicit Parser(ParseOptions o = {}) : opts_(o) {}
    Parser& with_context(std::shared_ptr<ParseContext> c) { ctx_ = std::move(c); return *this; }
    Parser& with_listener(std::shared_ptr<ParseListener> l) { listener_ = std::move(l); return *this; }
    std::vector<std::string> parse(const std::string& line) {
        if (ctx_ && listener_) ctx_->listener = listener_;
        std::vector<std::string> out;
        if (ctx_ && ctx_->cache.count(line)) return ctx_->cache[line];
        std::string cur;
        for (char c : line) {
            if (c == opts_.delim) { out.push_back(cur); cur.clear(); }
            else cur += c;
        }
        out.push_back(cur);
        if (ctx_) ctx_->cache[line] = out;
        return out;
    }

private:
    ParseOptions opts_;
    std::shared_ptr<ParseContext> ctx_;
    std::shared_ptr<ParseListener> listener_;
};
```

咱们再看 `framework/main.cpp` 里的调用。构造 `Parser` 时用了默认配置，随后只传入了待切分的文本：

```cpp
Parser p;
auto v = p.parse("a,b,c");
```

如果您只想换个分隔符，咱们可以把它写成函数的第二个参数。下面从 `function/parse.h` 的 14 行正文里摘出解析函数：

```cpp
inline std::vector<std::string> parse_csv(const std::string& line, char delim = ',') {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == delim) { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}
```

两边咱们都编过跑过，`-Wall -Wextra` 报的警告一个都没有。

## 代价

```text
           去注释的头文件行数  构建用时   可执行文件
framework         52       543 ms     23600 字节
function          14       262 ms     17336 字节
```

咱们只去掉两个头文件里独占一行的注释，空行和预处理指令都算了进去。框架版留下了 52 行。您从声明结果数组的位置数到写入最后一个字段，能看到这 8 行里还穿插了缓存查询。它们只占了解析函数的一部分，您不能据此推断其余代码从未执行。

咱们按表里早前一次构建的用时相减，框架版多用了约 280 毫秒。您复测时可以把编译和链接都算上，两个版本用的是相同的优化选项。您在头文件里能找到多出的 `<map>`、`<memory>` 和 `<functional>`，可咱们光看总时间还分不出各个头占了多少。

## 谁给解析器改过配置

咱们按头文件注释里假设的项目做个练习。下表数的是直接使用这些选项或成员的外部调用方，不代表解析器内部的访问次数。配套的 `main` 只有一处解析调用，用的是默认配置：

```text
parse()              12 个调用方
ParseOptions          2 个，都只设了 delim
ParseOptions::quote   0 个
ParseOptions::allow_escape   0 个
ParseOptions::trim_spaces    0 个
ParseOptions::max_fields     0 个
ParseListener         0 个，with_listener 从没被调过
ParseContext          1 个，只用了 errors
ParseContext::cache   0 个
ParseContext::threads 0 个
```

您要保留自选分隔符的调用，函数版现有的 `delim` 参数就够了。可要保留收集错误的用法，咱们还得定好什么算解析失败。比如未闭合的引号要不要报错？咱们在两版的循环里都找不到单独处理引号的代码。框架版的 `Parser::parse` 也没把错误写进 `errors`。

您再看看 `cache`。即使外面的代码没有直接访问它，只要咱们给解析器传了非空的上下文，`parse` 就会查上下文里的缓存，还会在没有命中的时候写入结果。

## 三年怎么加出来的

咱们按头文件注释里假设的时间顺序，看看每回想解决的问题：

第一年的设想是让同一段程序也读 TSV，也就是用制表符分隔的文本。眼前的样本只需要换掉逗号，靠 `delim` 就够了。您还可以在解析循环里找找，除了 `delim` 以外还读了 `ParseOptions` 的哪个成员？

第二年要显示大文件的读取进度。您站在 `parse` 里面，只知道当前这一行读到了哪个字符。咱们再往外看，读文件的循环正好知道自己读到了第几行。

到了第三年，咱们又想让几条线程分头解析，于是给 `ParseContext` 添了 `threads`。可您在函数体里找不到读这个字段的地方，改了它也不会多启动线程。

按上面的假设，咱们有 12 个调用方。去掉用了上下文的那个调用方，另外 11 个里至少还有一个设置了分隔符。使用上下文的调用方有没有同时设置分隔符，咱们从表里看不出来。您不能据此算出框架有 80% 的代码从未执行。

## 真需要那些功能怎么办

如果您只想把读入的一行按制表符切开，咱们用 `parse_csv(line, '\t')` 就行。各行的字段数是否一致，还得由读文件的代码检查。

要是您想每读一批就更新进度，可以把通知放在读文件的循环里。咱们用 `if (line_no % 1000 == 0) progress(line_no)` 就能按行数定期报告。

咱们也可以在读文件的时候分配任务，让线程池里的每个任务调用 `parse_csv`。这个函数用的是自己的局部变量，您还得保证它读取的字符串一直有效，而且没有别的线程同时改写。

您要是想换成分号，给现有的 `delim` 传入分号字符就行了。可您要问文件还剩多少行，咱们就得回到读文件的地方。

## -O0 也一样

咱们用 `-O0` 重编了两个版本，框架版用的时间仍比函数版长。您可以和表里 `-O2` 的结果对照，别把一次编译的差值当成固定开销。

## 原来的写法什么时候还能用

咱们会把调用方实际传入的选项摆在一起看。如果传入的分隔符不同，您可以直接沿用上面带默认参数的 `parse_csv`。等您需要把引号和转义配合起来处理，咱们再考虑用配置对象把规则放在一起。至于文件的读取进度，您看刚才的例子，在读文件的循环里就能报告。

## 参考

- [Martin Fowler：Yagni](https://martinfowler.com/bliki/Yagni.html)，可以对照文中保留一个尚未用上的选项要付出的代价。

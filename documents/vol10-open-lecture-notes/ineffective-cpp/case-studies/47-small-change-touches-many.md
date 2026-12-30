---
title: "User 的 email 改成 Email 对象，六个模块全部编不过：依赖是怎样形成的"
description: "把 User 的 email 从字符串换成 Email 对象，六个使用方一共报了七处编译错误。沿着注册、查询和导出代码查找依赖，再试试只改域名的大小写规则会牵涉哪些调用。"
chapter: 16
order: 47
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "新增一个枚举值，为什么要改十几个地方：switch 扩散和属性表"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# User 的 email 改成 Email 对象，六个模块全部编不过：依赖是怎样形成的

您要把邮箱地址里的域名统一改成小写，您会去改注册函数，还是去改按域名分组的统计函数？咱们从 `User` 的同一个字段找起，看看哪些调用需要知道地址是怎么存的。

## 一段看起来很合理的 User

您可以在仓库里找到配套的实验目录：

```text
code/volumn_codes/ineffective-cpp/47-small-change-touches-many/
```

咱们在 `tangled/` 里让各个函数直接读字符串字段，而在 `layered/` 里把提取域名等操作交给了 `Email`。下面摘的是 `tangled/user.h`，省去了 4 行注释：

```cpp
#pragma once
#include <cstdio>
#include <string>

struct User {
    std::string name;
    std::string email;                       // 要改成 Email
};
```

您看 `email` 的声明，咱们直接用了字符串。咱们在 `tangled/modules_impl.h` 里写了六个读这个字段的函数，您可以找找哪一个需要切出域名：

```cpp
// 模块 1:注册,自己验证 email 格式
bool register_user(User& u) {
    if (u.email.find('@') == std::string::npos) return false;     // 直接读 string
    return true;
}
// 模块 2:登录,用 email 查用户
std::string login_key(const User& u) {
    return u.email;                                               // 直接读 string
}
// 模块 3:通知,往 email 发邮件
void notify(const User& u, const std::string& msg) {
    std::printf("to %s: %s\n", u.email.c_str(), msg.c_str());     // 直接读 string
}
// 模块 4:搜索,按 email 前缀搜
bool matches(const User& u, const std::string& prefix) {
    return u.email.compare(0, prefix.size(), prefix) == 0;       // 直接读 string
}
// 模块 5:统计,按域名分组
std::string domain_of(const User& u) {
    auto at = u.email.find('@');
    return at == std::string::npos ? "" : u.email.substr(at + 1); // 直接读 string
}
// 模块 6:导出,CSV 转义
std::string csv_escape(const User& u) {
    return "\"" + u.email + "\"";                                 // 直接读 string
}
```

咱们顺着 `u.email` 找到了六个使用它的函数。模块 1 查的是有没有 `@`，而模块 5 还要取出 `@` 后面的域名。到了模块 6，咱们又得给导出的字段加引号。

咱们给 g++ 加了 `-O2` 开启优化，打开 `-Wall -Wextra` 也没收到编译器的警告。这个版本的 `main` 只检查注册能否成功和域名是否符合预期，程序正常退出了。

## 把字段换成对象再编一次

为了看清哪些地方依赖字符串，咱们在副本里只改 `tangled/user.h` 的成员声明。原来的 `std::string email` 换成了 `struct Email { std::string s; } email`。您把六个函数的写法都保留下来，重新编译以后就能按函数数出下面的错误：

```text
模块 1  register_user   1 个 error
模块 2  login_key       1 个 error
模块 3  notify          1 个 error
模块 4  matches         1 个 error
模块 5  domain_of       2 个 error
模块 6  csv_escape      1 个 error
```

咱们把诊断按函数分组，六个函数合计报了七处错误。您看 `domain_of`，找 `@` 的时候用了 `find`，而切出域名还得调 `substr`。字段换成了没有这些方法的 `Email`，这个函数里就有两行编不过了。

## 依赖是怎样形成的

咱们拿 `login_key` 看一次不太显眼的依赖。它没用到字符串的任何成员函数，函数体里写的只有一句 `return u.email`。可您看返回类型，函数答应交给调用方的是 `std::string`。

字段本身就是字符串的时候，咱们直接返回它就行了。换成了 `Email` 以后，编译器找不到从这个对象到字符串的转换。这也解释了为什么只找 `find` 和 `substr` 会漏掉登录函数。

您再比较模块 1 和模块 5 的代码。两边都查找了 `@`，只有统计函数用到了它后面的内容。要是地址的分隔规则有变，咱们得分别核对注册和统计的处理。

## 同一个字段在哪些表达式里出现

请您在 `tangled/` 目录里查一下源码中直接读取字段的位置：

```text
grep -n "u.email" modules_impl.h
```

咱们按函数名把结果归到一起，就能看出前面的六个使用方。您用编辑器查找成员的引用也可以，还能把别的类型里同名的字段区分开。

您要是只想改域名的提取方式，可以从模块 1 的检查读到模块 5 的切分。至于模块 6 给字段加的引号，咱们还得另查导出的格式要求。

## 让 Email 自己提供域名

咱们换到 `layered/user.h`，把提取域名和比较前缀的方法放在存储字符串的类里：

```cpp
class Email {
public:
    static bool valid(const std::string& s) { return s.find('@') != std::string::npos; }
    static Email parse(const std::string& s) { return Email(s); }
    const std::string& str() const { return s_; }
    std::string domain() const {
        auto at = s_.find('@');
        return at == std::string::npos ? "" : s_.substr(at + 1);
    }
    bool starts_with(const std::string& p) const { return s_.compare(0, p.size(), p) == 0; }
    std::string csv() const { return "\"" + s_ + "\""; }

private:
    explicit Email(const std::string& s) : s_(s) {}
    std::string s_;
};

struct User {
    std::string name;
    Email email;                             // 已经是 Email 了
};
```

您看 `Email::parse` 的函数体，它调用了私有构造函数，按原样存下传进来的字符串。现在咱们还没在这里做验证，检查有没有 `@` 用的是另一个函数 `valid`。

咱们再看下面六个函数里还有谁直接调用了 `find` 或 `substr`。您再回到上面的 `Email`，就能看到 `valid` 查找分隔符时用了 `find`，而 `domain` 还要用 `substr` 取出域名：

```cpp
bool register_user(User& u) { return Email::valid(u.email.str()); }
std::string login_key(const User& u) { return u.email.str(); }
void notify(const User& u, const std::string& msg) { std::printf("to %s: %s\n", u.email.str().c_str(), msg.c_str()); }
bool matches(const User& u, const std::string& prefix) { return u.email.starts_with(prefix); }
std::string domain_of(const User& u) { return u.email.domain(); }
std::string csv_escape(const User& u) { return u.email.csv(); }
```

这回咱们在 `domain_of` 里只调用了 `domain()`。不过 `notify` 还得从 `str()` 取出字符串，才能把 `c_str()` 的结果传给打印函数。您要是打算改掉 `str()` 的返回类型，还得检查通知函数的调用。

## 改域名大小写和改字符串类型

假如您只想在读入时把域名转成小写，咱们可以在 `Email::parse` 里做一次转换。只要各处创建对象时用的都是这个入口，原来的调用语句就可以不动。到了 `tangled/`，咱们也可以在写入字段的地方统一处理。这样模块 1 读到的地址和模块 5 用来提取域名的地址就一致了。

您再试试把 `Email` 的成员 `s_` 换成 `std::wstring`，`str()` 的返回类型要不要跟着改？

保留原来的返回类型，咱们就得把存储的内容转回原来的编码，还得保证返回的引用在使用期间有效。要是连返回类型也换了，您就得核对 `login_key` 和 `notify` 能不能直接使用宽字符串。咱们还得看注册时的 `valid`。如果它接收的仍是 `const std::string&`，`register_user` 传过去的宽字符串也不符合要求。

## 代价

咱们早前的笔记把新增的类算成了 24 行，原版没有这个类就记成了 0 行。笔记没留下从哪一行数到哪一行的说明，所以不能拿 24 行当成两版的总行数差。您要比较两套代码的规模，可以把每个目录里的 `user.h`、`modules_impl.h` 和 `main.cpp` 放在一起数，连同注释和空行都按相同的方式处理。

## 关掉优化还能复现换类型时的报错吗

咱们用 `-O0` 关掉优化，再和 `-O2` 下的结果对照。两种写法各自的 `main` 都只检查了注册结果和域名。您在原版的副本里只换字段类型再编，两档下都能复现上表按函数列出的编译错误。

## 原来的写法什么时候还能用

如果您只需要把名字显示出来，咱们可以直接把字符串传给显示函数。可要是注册和统计都在各自找邮箱地址的分隔符，咱们就可以把取域名的规则写到一个函数里。您决定要不要专门写一个类时，还可以看看哪些操作用的是同一份存储。

## 参考

- [Martin Fowler：Tell Don’t Ask](https://martinfowler.com/bliki/TellDontAsk.html)，对照把数据和操作放在一起的理由，也看看作者为什么仍然保留查询方法。

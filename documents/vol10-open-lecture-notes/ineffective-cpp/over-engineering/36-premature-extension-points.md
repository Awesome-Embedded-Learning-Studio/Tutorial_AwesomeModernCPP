---
title: "文档类预留了三种扩展点，打印一行文本用到了哪几种？"
description: "给文档添加一段文字再打印，程序用到了 Visitor，却没有设置保存策略，也没登记观察者。扩展版头文件有 66 行，比只保留现有功能的版本多出 50 多行。只存文本、负责打印的头文件有 15 行。"
chapter: 16
order: 36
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
  - "全局单例 Logger，测试之间互相污染：去掉单例后初始化和清理交给谁"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 文档类预留了三种扩展点，打印一行文本用到了哪几种？

咱们给文档添一段文字，调用方要的只是把它印出来。您翻到 `Document` 的声明，却发现里面还预留了保存策略、通知界面和遍历元素的接口。要看今天用上了哪几个，咱们得回到调用处。

## 打印一段文本要经过谁

配套代码放在了 `code/volumn_codes/ineffective-cpp/36-premature-extension-points/`。咱们把预留了接口的版本放在 `extension/`，只保留当前用法的版本放在 `minimal/`。请您读读 `extension/doc.h`，看看哪些地方用到了 `Visitor`、`SaveStrategy` 和 `DocObserver`。这里省去了开头的 6 行注释：

```cpp
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct Visitor;
struct Element {
    virtual ~Element() = default;
    virtual void accept(Visitor&) = 0;
};
struct Text : Element {
    std::string text;
    explicit Text(std::string t) : text(std::move(t)) {}
    void accept(Visitor& v) override;
};
struct Image : Element {
    std::string src;
    explicit Image(std::string s) : src(std::move(s)) {}
    void accept(Visitor& v) override;
};
struct Visitor {
    virtual ~Visitor() = default;
    virtual void visit(Text&) = 0;
    virtual void visit(Image&) = 0;
};
inline void Text::accept(Visitor& v) { v.visit(*this); }
inline void Image::accept(Visitor& v) { v.visit(*this); }

struct SaveStrategy {
    virtual ~SaveStrategy() = default;
    virtual void save(const std::string&) = 0;
};

struct DocObserver {
    virtual ~DocObserver() = default;
    virtual void on_change(int rev) = 0;
};

struct Document {
    void add(std::shared_ptr<Element> e) {
        elems_.push_back(e);
        ++rev_;
        for (auto* o : obs_) o->on_change(rev_);
    }
    void accept(Visitor& v) {
        for (auto& e : elems_) e->accept(v);
    }
    void set_save(std::unique_ptr<SaveStrategy> s) { save_ = std::move(s); }
    void save() {
        if (save_) save_->save("doc");
    }
    void subscribe(DocObserver* o) { obs_.push_back(o); }

private:
    std::vector<std::shared_ptr<Element>> elems_;
    std::unique_ptr<SaveStrategy> save_;
    std::vector<DocObserver*> obs_;
    int rev_ = 0;
};
```

咱们在 `main.cpp` 里加了一段文字。您看打印的时候，传给 `accept` 的是哪一个对象：

```cpp
Document d;
d.add(std::make_shared<Text>("hello"));
struct Printer : Visitor {
    void visit(Text& t) override { std::printf("%s\n", t.text.c_str()); }
    void visit(Image&) override {}
} p;
d.accept(p);
```

咱们在 `minimal/` 里用 `vector<string>` 保存文本，给 `Document` 写了 `add_text` 和 `print` 两个方法。这个头文件只有 15 行的内容。两版程序都印出了同样的文字，咱们用 `-Wall -Wextra` 编译也没收到警告。

## `extension/` 版的代价

```text
             头文件行数   构建用时    可执行文件
extension         66       478 ms     19656 字节
minimal           15       233 ms     16536 字节
```

咱们按 `doc.h` 的物理行计数，注释和空行也算了进去。扩展版的 66 行去掉开头那几行注释，余下 60 行就是上面的摘录。您可以从 `add` 跟到 `accept`，文档逐个访问元素的时候，文本对象会调用访问者的 `visit`。真正打印文字的 `printf` 在 `main.cpp` 里的 `Printer` 中。

表里的时间是早前一次构建的记录。您可以在配套目录里用 g++ 的 `-O2` 档复测，两版的入口分别是 `extension/main.cpp` 和 `minimal/main.cpp`。咱们复测时给两版都计入了编译和链接的时间。

## 三个扩展点，一个有调用方

咱们对照 `main` 里的调用，按接口分别查查程序用到了哪些功能：

- `Visitor`：1 个实现，就是 `main` 里的 `Printer`。您对照 `minimal/` 里的 `print`，就能看出另一版为了打印文本还得写一个类。
- `SaveStrategy`：本次设置了 0 个保存策略，程序也没调用 `save()`，所以连里面的指针检查都没有执行。
- `DocObserver`：本次登记了 0 个观察者。`add` 的确执行了，不过 `obs_` 是空的，循环体没有执行。

咱们在 `main` 里找不到设置保存策略和订阅通知的调用。可您要改 `add`，还是得读一遍它通知观察者的循环。

## 以后真来了怎么办

假如咱们要支持保存文档，可以从当前需要的格式写起。等有了另一种格式，您可以对照两个实现的参数，看看能不能共用同一个保存文件的接口。

回到 `extension/` 的实现，您还得顺着 `set_save` 去查 `save_` 什么时候才有值。您再看看调用策略的那一行，即使装上了策略，`save_->save("doc")` 交过去的也只是固定的字符串。要保存实际的文档内容，咱们还得决定怎样把元素交给策略。

假如界面只想刷新改过的那一段，您拿到 `on_change(int rev)` 的通知能找到它吗？`rev` 告诉咱们文档改到了第几版。界面还得知道哪个元素变了，咱们就得重新考虑回调的参数。

## 加一种元素

要是您想在 `extension/` 里插入一张表格，咱们可以从 `Element` 派生出 `Table`，再实现它的 `accept` 方法。假如咱们沿用前面的纯虚函数写法，给 `Visitor` 增加纯虚的 `visit(Table&)`，现有的 `Printer` 就得覆盖这个方法才能继续创建对象。您暂时不想打印表格的话，可以给它写个空的函数体。

`minimal/` 里存的只有文本。咱们可以另加一个 `vector<Table>` 和一个 `add_table` 方法，不过您要是希望表格和文字按插入顺序打印，还得有地方记录两者的相对位置。

## -O0 也一样

咱们改用 `-O0` 复测，计入编译和链接的时间以后，扩展版的构建用时仍然较长。您也可以拿 `-O2` 那次的两个头文件比一比，换优化选项并没有改变要维护的声明。

## 原来的写法什么时候还能用

如果咱们已经有了两种保存格式，可以把它们要用的文档内容和报错方式列出来比。两边需要的参数相同，调用方又要在运行时挑选保存的格式，这时再引入保存策略就有了具体的用途。

再看刚才的观察者，您还不知道界面要的是版本号还是元素位置，咱们就不用急着写回调。极限编程里常提到的 YAGNI，说的就是别为猜测中的需求提前实现功能。

## 参考

- [Martin Fowler：Yagni](https://martinfowler.com/bliki/Yagni.html)，讨论提前实现尚未确定的功能会增加哪些维护工作。

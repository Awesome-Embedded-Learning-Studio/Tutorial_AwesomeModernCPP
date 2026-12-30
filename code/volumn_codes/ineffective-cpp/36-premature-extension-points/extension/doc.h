#pragma once
// Ineffective C++ 36 - 一个文档类，为「以后可能要」预留了三种扩展点
//
// Visitor 给「以后要遍历元素做不同事」预留，可今天只有打印一个用途。
// SaveStrategy 给「以后要换保存格式」预留，可 set_save 从没被调过。
// DocObserver 给「以后要通知 UI」预留，可 subscribe 从没被调过。
// 28 行里 24 行是为三个还没来的需求写的，今天要维护它们、编译它们、读懂它们。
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
inline void Text::accept(Visitor& v) {
    v.visit(*this);
}
inline void Image::accept(Visitor& v) {
    v.visit(*this);
}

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
        for (auto* o : obs_)
            o->on_change(rev_);
    }
    void accept(Visitor& v) {
        for (auto& e : elems_)
            e->accept(v);
    }
    void set_save(std::unique_ptr<SaveStrategy> s) { save_ = std::move(s); }
    void save() {
        if (save_)
            save_->save("doc");
    }
    void subscribe(DocObserver* o) { obs_.push_back(o); }

  private:
    std::vector<std::shared_ptr<Element>> elems_;
    std::unique_ptr<SaveStrategy> save_;
    std::vector<DocObserver*> obs_;
    int rev_ = 0;
};

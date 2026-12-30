#pragma once
// Ineffective C++ 37 - 一个 parse_csv 函数，三年长成了一个「解析框架」
//
// 最开始:std::vector<std::string> parse_csv(const std::string& line)
// 第一年:加了 ParseOptions(分隔符、引号、转义)，因为「以后可能要解析 TSV」
// 第二年:加了 ParseListener(进度回调)，因为「大文件解析要显示进度」
// 第三年:加了 ParseContext(缓存、错误收集、线程数)，因为「要支持并行解析」
// 今天数一下调用方:parse 12 个，ParseOptions 2 个(都只用 delim)，
// ParseListener 0 个，ParseContext 1 个(只用 errors)。51 行里 40 行没人调。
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
    Parser& with_context(std::shared_ptr<ParseContext> c) {
        ctx_ = std::move(c);
        return *this;
    }
    Parser& with_listener(std::shared_ptr<ParseListener> l) {
        listener_ = std::move(l);
        return *this;
    }
    std::vector<std::string> parse(const std::string& line) {
        if (ctx_ && listener_)
            ctx_->listener = listener_;
        std::vector<std::string> out;
        if (ctx_ && ctx_->cache.count(line))
            return ctx_->cache[line];
        std::string cur;
        for (char c : line) {
            if (c == opts_.delim) {
                out.push_back(cur);
                cur.clear();
            } else
                cur += c;
        }
        out.push_back(cur);
        if (ctx_)
            ctx_->cache[line] = out;
        return out;
    }

  private:
    ParseOptions opts_;
    std::shared_ptr<ParseContext> ctx_;
    std::shared_ptr<ParseListener> listener_;
};

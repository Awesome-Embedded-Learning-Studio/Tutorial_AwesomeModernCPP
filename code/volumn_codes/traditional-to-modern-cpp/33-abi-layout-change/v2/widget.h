#pragma once
// 库的 v2 头文件:在 a_ 前面插了一个 int tag_，成员偏移全挪了
class Widget {
  public:
    Widget(int a, int b);
    int a() const;
    int b() const;
    int sum() const;

  private:
    int tag_; // 新加,放在最前面
    int a_;
    int b_;
};

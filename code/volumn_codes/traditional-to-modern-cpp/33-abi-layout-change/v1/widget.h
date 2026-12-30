#pragma once
// 库的 v1 头文件:Widget 有两个 int
class Widget {
  public:
    Widget(int a, int b);
    int a() const;
    int b() const;
    int sum() const;

  private:
    int a_;
    int b_;
};

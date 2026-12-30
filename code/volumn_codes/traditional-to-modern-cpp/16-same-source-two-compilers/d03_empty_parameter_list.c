// 空参数列表:C 里表示参数未指定,C++ 里表示没有参数
int g();
int caller(void) {
    return g(1, 2);
}

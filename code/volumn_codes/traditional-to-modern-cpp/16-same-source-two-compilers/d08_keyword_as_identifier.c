// 把 C++ 的关键字当普通标识符:C 里完全合法
int new = 1, class = 2;
int sum(void) {
    return new + class;
}

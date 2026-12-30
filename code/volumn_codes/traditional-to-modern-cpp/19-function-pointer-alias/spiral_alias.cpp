// 同一个声明，用 using 一层一层起名
//
// 内层:接受 char* 返回 char* 的函数
// 中层:返回「内层函数的指针」的函数(无参)
// 外层:5 个「中层函数的指针」的数组
using inner = char* (*)(char*); // 接受 char* 返回 char*
using middle = inner (*)();     // 无参，返回 inner
using outer = middle[5];        // 5 个 middle

outer a;

char* (*(*raw_a[5])())(char*); // 不用别名的原始声明

int main() {
    outer& ref = a; // 两个声明是同一个类型,能绑引用
    outer& ref2 = raw_a;
    (void)ref;
    (void)ref2;
    return 0;
}

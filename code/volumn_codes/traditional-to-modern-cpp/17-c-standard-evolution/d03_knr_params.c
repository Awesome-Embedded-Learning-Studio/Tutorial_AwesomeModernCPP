/* 点 3:old-style(K&R)参数声明
 *
 * c23 正式删除(Removed features 第一条)。gcc c23 降为警告，加 -pedantic-errors 变 error；clang c23
 * 直接 error
 */
int add(a, b)
int a;
int b;
{
    return a + b;
}
int main(void) {
    return add(1, 2);
}

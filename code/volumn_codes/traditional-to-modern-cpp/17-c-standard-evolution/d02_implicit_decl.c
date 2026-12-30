/* 点 2:隐式函数声明
 *
 * gnu89: warning，默认当 int 返回
 * c99 起: error
 */
int main(void) {
    int n = strlen("abc");
    return n;
}

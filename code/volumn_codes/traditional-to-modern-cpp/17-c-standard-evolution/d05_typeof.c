/* 点 5:typeof
 *
 * c23 之前: GNU 扩展(gnu99 起有)，-std=c11 不认
 * c23: typeof 进标准
 */
int f(int x) {
    return x;
}
int main(void) {
    typeof(f(1)) y = 3;
    return y;
}

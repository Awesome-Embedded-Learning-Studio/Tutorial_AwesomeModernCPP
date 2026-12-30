/* 点 4:true / false / bool
 *
 * c23 之前: 不是关键字，没有 <stdbool.h> 就编不过
 * c23: bool、true、false 成了关键字
 */
int main(void) {
    bool b = true;
    return b ? 0 : 1;
}

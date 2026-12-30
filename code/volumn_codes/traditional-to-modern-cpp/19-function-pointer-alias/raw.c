/* 一个「信号处理器表」的声明，不缩写
 *
 * sig_table 是一个数组，10 个元素，每个元素是一个指针，指向「接受两个参数(int, const char*)返回
 * void」的函数。 读法从 sig_table 出发往右再往左:数组 → 指针 → 函数 → 返回 void
 */
#include <stdio.h>

void on_int(int sig, const char* name) {
    printf("int handler %d %s\n", sig, name);
}
void on_term(int sig, const char* name) {
    printf("term handler %d %s\n", sig, name);
}

void (*sig_table[10])(int, const char*);

int main(void) {
    sig_table[0] = on_int;
    sig_table[1] = on_term;
    sig_table[0](2, "SIGINT");
    sig_table[1](15, "SIGTERM");
    return 0;
}

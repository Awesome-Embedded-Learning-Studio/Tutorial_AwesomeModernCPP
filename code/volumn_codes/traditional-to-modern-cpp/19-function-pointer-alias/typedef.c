/* C 的 typedef，一层一层起名 */
#include <stdio.h>

typedef void (*sig_handler)(int, const char*); /* 函数指针起名 */
typedef sig_handler sig_table_t[10];           /* 数组起名 */

void on_int(int sig, const char* name) {
    printf("int handler %d %s\n", sig, name);
}
void on_term(int sig, const char* name) {
    printf("term handler %d %s\n", sig, name);
}

sig_table_t sig_table;

int main(void) {
    sig_table[0] = on_int;
    sig_table[1] = on_term;
    sig_table[0](2, "SIGINT");
    sig_table[1](15, "SIGTERM");
    return 0;
}

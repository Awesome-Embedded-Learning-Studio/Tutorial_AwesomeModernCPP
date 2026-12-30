/* C 结构体布局:同样的成员,换顺序 sizeof 不一样 */
#include <stddef.h>
#include <stdio.h>

struct A {
    char c;
    int i;
    char d;
}; /* 1 + 3 pad + 4 + 1 + 3 pad = 12 */
struct B {
    int i;
    char c;
    char d;
}; /* 4 + 1 + 1 + 2 pad = 8 */

int main(void) {
    printf("A: size=%zu  c@%zu i@%zu d@%zu\n", sizeof(struct A), offsetof(struct A, c),
           offsetof(struct A, i), offsetof(struct A, d));
    printf("B: size=%zu  i@%zu c@%zu d@%zu\n", sizeof(struct B), offsetof(struct B, i),
           offsetof(struct B, c), offsetof(struct B, d));
    printf("alignof A=%zu B=%zu\n", _Alignof(struct A), _Alignof(struct B));
    return 0;
}

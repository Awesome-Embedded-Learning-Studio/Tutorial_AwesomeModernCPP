#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int value;
} Reading;

int main(void) {
    Reading* p = malloc(sizeof *p);
    if (!p)
        return 1;
    *p = (Reading){42};
    printf("C: bytes=%zu value=%d\n", sizeof *p, p->value);
    free(p);
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    char* p = malloc(257);
    if (!p)
        return 1;
    memset(p, 'a', 256);
    p[256] = '\0';
    printf("C: bytes=257 length=%zu\n", strlen(p));
    free(p);
}

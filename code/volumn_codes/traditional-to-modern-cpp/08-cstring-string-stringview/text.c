#include <stdio.h>
#include <string.h>

int main(void) {
    char source[] = "green";
    const char* borrowed = source;
    char copy[sizeof source];
    memcpy(copy, source, sizeof source);
    source[0] = 'G';
    printf("C: bytes=%zu source=%s pointer=%s copy=%s\n", sizeof copy, source, borrowed, copy);
}

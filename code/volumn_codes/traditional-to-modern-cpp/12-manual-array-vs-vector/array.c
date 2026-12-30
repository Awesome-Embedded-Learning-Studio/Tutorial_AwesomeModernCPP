#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int* data;
    size_t size;
    size_t capacity;
} Array;

static int resize_storage(Array* a, size_t n) {
    if (!n || n < a->size || n > SIZE_MAX / sizeof *a->data)
        return 0;
    int* next = realloc(a->data, n * sizeof *next);
    if (!next)
        return 0;
    a->data = next;
    a->capacity = n;
    return 1;
}

static int push(Array* a, int value) {
    if (a->size == a->capacity) {
        if (a->capacity > SIZE_MAX / 2)
            return 0;
        if (!resize_storage(a, a->capacity ? a->capacity * 2 : 1))
            return 0;
    }
    a->data[a->size++] = value;
    return 1;
}

int main(void) {
    Array a = {0};
    const size_t saved = 1;
    uintptr_t before = 0;
    printf("C capacity:");
    for (int i = 1; i <= 5; ++i) {
        if (!push(&a, i))
            goto failure;
        if (i == 4)
            before = (uintptr_t)&a.data[saved];
        printf(" %zu", a.capacity);
    }
    printf(" index1=%d\n", a.data[saved]);
    printf("address_changed=%d\n", before != (uintptr_t)&a.data[saved]);
    a.size = 2;
    printf("resize: %zu/%zu\n", a.size, a.capacity);
    if (!resize_storage(&a, a.size))
        goto failure;
    printf("shrink: %zu/%zu\n", a.size, a.capacity);
    a.size = 0;
    printf("clear: %zu/%zu\n", a.size, a.capacity);
    free(a.data);
    return 0;
failure:
    free(a.data);
    return 1;
}

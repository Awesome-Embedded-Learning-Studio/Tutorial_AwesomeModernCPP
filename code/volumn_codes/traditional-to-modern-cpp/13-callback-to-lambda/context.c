#include <stdio.h>

typedef void (*Callback)(void* ctx, int value);

static void visit(Callback cb, void* ctx) {
    cb(ctx, 3);
    cb(ctx, 4);
}

static void add(void* ctx, int value) {
    int* sum = ctx;
    *sum += value;
}

int main(void) {
    int sum = 0;
    visit(add, &sum);
    printf("C: sum=%d\n", sum);
}

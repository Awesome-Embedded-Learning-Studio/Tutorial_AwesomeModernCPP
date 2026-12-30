#include "channel.h"

#include <stdio.h>

static void add(void* ctx, int value) {
    int* sum = ctx;
    *sum += value;
}

static int listen(int* sum, int forget) {
    if (!register_cb(add, sum))
        return 0;
    int other = 0;
    int duplicate = register_cb(add, sum);
    int wrong = unregister_cb(add, &other);
    printf("C: duplicate=%d wrong_context=%d\n", duplicate, wrong);
    emit(3);
    if (forget)
        return 1;
    return unregister_cb(add, sum);
}

int main(void) {
    for (int forget = 0; forget <= 1; ++forget) {
        int sum = 0;
        if (!listen(&sum, forget))
            return 1;
        // Keep sum alive for the late event, then repair the missing unregister.
        int late = emit(4);
        printf("C: forget=%d late=%d sum=%d\n", forget, late, sum);
        if (forget && !unregister_cb(add, &sum))
            return 1;
    }
}

#include "channel.h"

static Callback current;
static void* context;

int register_cb(Callback cb, void* ctx) {
    if (!cb || !ctx || current)
        return 0;
    current = cb;
    context = ctx;
    return 1;
}

int unregister_cb(Callback cb, void* ctx) {
    if (!current || current != cb || context != ctx)
        return 0;
    current = 0;
    context = 0;
    return 1;
}

int emit(int value) {
    if (!current)
        return 0;
    current(context, value);
    return 1;
}

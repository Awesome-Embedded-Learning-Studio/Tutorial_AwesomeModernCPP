#ifndef POINTERS_CHANNEL_H
#define POINTERS_CHANNEL_H

#ifdef __cplusplus
extern "C" {
#endif

// One synchronous subscriber. All calls happen on the same thread.
typedef void (*Callback)(void* ctx, int value);
int register_cb(Callback cb, void* ctx);
int unregister_cb(Callback cb, void* ctx);
int emit(int value);

#ifdef __cplusplus
}
#endif
#endif

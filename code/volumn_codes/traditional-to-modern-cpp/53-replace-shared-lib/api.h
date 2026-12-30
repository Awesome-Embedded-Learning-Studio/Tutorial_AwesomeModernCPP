#pragma once
struct Pair {
#ifdef WIDE
    int tag;
#endif
    int a, b;
};
#ifdef __cplusplus
extern "C"
#endif
    void fill(struct Pair* p);

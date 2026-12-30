#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <time.h>
void mark(const char* event) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    dprintf(1, "%ld.%09ld %s\n", (long)t.tv_sec, t.tv_nsec, event);
}
__attribute__((constructor(200))) static void early(void) {
    mark("C hook");
}
#ifdef C_ONLY
int main(void) {
    mark("main");
}
#endif

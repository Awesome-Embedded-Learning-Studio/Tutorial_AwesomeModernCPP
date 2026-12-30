#include <stdlib.h>
#include <unistd.h>
static void normal(void) {
    write(1, "E", 1);
}
static void quick(void) {
    write(1, "Q", 1);
}
void callbacks(void) {
    if (atexit(normal) || at_quick_exit(quick))
        _exit(1);
}
#ifdef C_ONLY
int main(void) {
    callbacks();
    return 0;
}
#endif

#include <stdlib.h>
static int fail;
void refuse_once(void) {
    fail = 1;
}
void* allocate(size_t bytes) {
    if (fail) {
        fail = 0;
        return NULL;
    }
    return malloc(bytes ? bytes : 1);
}
void release(void* ptr) {
    free(ptr);
}
#ifdef C_ONLY
#    include <stdio.h>
int main(void) {
    refuse_once();
    void* ptr = allocate(sizeof(int));
    printf("C null=%d\n", ptr == NULL);
    release(ptr);
}
#endif

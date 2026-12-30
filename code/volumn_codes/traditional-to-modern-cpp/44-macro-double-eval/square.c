#include <stdio.h>
#define SQUARE(x) ((x) * (x))
static int calls;
static int sample(void) {
    ++calls;
    return 5;
}
static inline int square(int x) {
    return x * x;
}
#ifdef __cplusplus
template <class T> T square_once(T x) {
    return x * x;
}
#endif
int main(void) {
    int result = SQUARE(sample());
    printf("macro=%d calls=%d\n", result, calls);
    calls = 0;
    result = square(sample());
    printf("inline=%d calls=%d\n", result, calls);
#ifdef __cplusplus
    calls = 0;
    result = square_once(sample());
    printf("template=%d calls=%d\n", result, calls);
#endif
}

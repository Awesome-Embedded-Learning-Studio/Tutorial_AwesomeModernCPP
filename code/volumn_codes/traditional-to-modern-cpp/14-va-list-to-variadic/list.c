#include <stdarg.h>
#include <stdio.h>

// This exercise requires count >= 1 and exactly count arguments of type int.
static int max_list(unsigned count, ...) {
    va_list args;
    va_start(args, count);
    int best = va_arg(args, int);
    for (unsigned i = 1; i < count; ++i) {
        int value = va_arg(args, int);
        if (value > best)
            best = value;
    }
    va_end(args);
    return best;
}

static int mini_sprintf(char* out, size_t capacity, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(out, capacity, fmt, args);
    va_end(args);
    return n;
}

int main(void) {
    char out[32];
    int best = max_list(3, 3, 7, 9);
    int n = mini_sprintf(out, sizeof out, "max=%d", best);
    if (n < 0 || (size_t)n >= sizeof out)
        return 1;
    printf("C: %s length=%d short_count=%d\n", out, n, max_list(2, 3, 7, 9));
#ifdef WRONG_TYPE
    return max_list(2, 3, 7.5);
#elif defined(WRONG_WRAPPER)
    return mini_sprintf(out, sizeof out, "%d", "bad");
#elif defined(WRONG_SPRINTF)
    return sprintf(out, "%d", "bad");
#endif
}

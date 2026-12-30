#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static void swap_bytes(void* a, void* b, size_t n) {
    unsigned char tmp[sizeof(uint32_t)];
    if (n > sizeof tmp)
        return;
    memcpy(tmp, a, n);
    memcpy(a, b, n);
    memcpy(b, tmp, n);
}

int main(void) {
    uint32_t x = 42, y = 7;
    swap_bytes(&x, &y, sizeof x);
    printf("C: %" PRIu32 " %" PRIu32 "\n", x, y);

    uint32_t count = 42;
    float scale = 1.5f;
    _Static_assert(sizeof count == sizeof scale, "need equal widths");
    swap_bytes(&count, &scale, sizeof count);
    // Inspect the representation without evaluating the modified float.
    uint32_t bits;
    memcpy(&bits, &scale, sizeof bits);
    printf("mixed: bytes=%zu count=%" PRIu32 " scale_bits=%08" PRIx32 "\n", sizeof count, count,
           bits);
}

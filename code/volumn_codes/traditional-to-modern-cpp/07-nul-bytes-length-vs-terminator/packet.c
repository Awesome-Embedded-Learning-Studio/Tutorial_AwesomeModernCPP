#include <stdio.h>
#include <string.h>

int main(void) {
    char data[sizeof "ab\0cd"] = {0};
    const char other[] = "ab\0cX";
    size_t n = fread(data, 1, sizeof data - 1, stdin);
    if (n != sizeof data - 1 || ferror(stdin))
        return 1;
    printf("C: read=%zu sizeof=%zu strlen=%zu\n", n, sizeof data, strlen(data));
    for (size_t i = 0; i < n; ++i)
        printf("%02x ", (unsigned)(unsigned char)data[i]);
    printf("| %02x\n", (unsigned)(unsigned char)data[n]);
    printf("strcmp=%d memcmp4=%d memcmp5_positive=%d\n", strcmp(data, other),
           memcmp(data, other, 4), memcmp(data, other, n) > 0);
}

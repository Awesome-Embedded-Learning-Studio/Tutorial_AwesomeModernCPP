#include <errno.h>
#include <stdio.h>
// Read just the first byte. Negative values indicate failure.
int read_config_errno(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f)
        return -1;
    errno = 0;
    int ch = fgetc(f);
    int saved = errno;
    fclose(f);
    if (ch == EOF) {
        errno = saved ? saved : EINVAL;
        return -1;
    }
    return ch;
}
int read_config_code(const char* path, int* out) {
    int value = read_config_errno(path);
    if (value < 0)
        return errno;
    *out = value;
    return 0;
}
#ifndef LIB_ONLY
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    const char* path = argv[1];
    int value = 99;
    // begin code
    int rc = read_config_code(path, &value);
    if (rc)
        printf("code=%d out=%d\n", rc, value);
    // end code
    // begin errno
    if (read_config_errno(path) < 0) {
        int saved = errno;
        printf("errno=%d\n", saved);
    }
    // end errno
    return rc == ENOENT ? 0 : 1;
}
#endif

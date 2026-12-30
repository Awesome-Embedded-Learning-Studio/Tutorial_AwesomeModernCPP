#include <stdio.h>

// The harness keeps a rescue handle so a missed close can be measured and repaired.
static FILE* pending;
static int closes;

static int copy_record(const char* path, FILE* out) {
    FILE* in = fopen(path, "rb");
    if (!in)
        return -1;
    pending = in;
    int result = 1;
    int a = fgetc(in);
    if (a == EOF)
        goto cleanup;
    result = 2;
    int b = fgetc(in);
    if (b == EOF)
        goto cleanup;
    result = 3;
    int c = fgetc(in);
    if (c == EOF)
        goto cleanup;
    if (c == '!') {
#ifdef MISSED_CLOSE
        return 4;
#else
        result = 4;
        goto cleanup;
#endif
    }
    result = (fputc(a, out) == EOF || fputc(b, out) == EOF || fputc(c, out) == EOF) ? -1 : 0;
cleanup:
    if (fclose(in) != 0)
        result = -1;
    pending = NULL;
    ++closes;
    return result;
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    FILE* out = tmpfile();
    if (!out)
        return 1;
    int result = copy_record(argv[1], out);
    long written = ftell(out);
    printf("result=%d written=%ld closes=%d pending=%d\n", result, written, closes,
           pending != NULL);
    if (pending && fclose(pending) != 0)
        return 1;
    return fclose(out) != 0 || written < 0 || result < 0;
}

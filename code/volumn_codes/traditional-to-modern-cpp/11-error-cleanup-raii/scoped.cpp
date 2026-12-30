#include <cstdio>
#include <memory>

static int closes;
static bool close_failed;

struct CloseInput {
    void operator()(std::FILE* in) const noexcept {
        close_failed = std::fclose(in) != 0;
        ++closes;
    }
};

int copy_record(const char* path, std::FILE* out) {
    std::unique_ptr<std::FILE, CloseInput> in(std::fopen(path, "rb"));
    if (!in)
        return -1;
    int a = std::fgetc(in.get());
    if (a == EOF)
        return 1;
    int b = std::fgetc(in.get());
    if (b == EOF)
        return 2;
    int c = std::fgetc(in.get());
    if (c == EOF)
        return 3;
    if (c == '!')
        return 4;
    return (std::fputc(a, out) == EOF || std::fputc(b, out) == EOF || std::fputc(c, out) == EOF)
               ? -1
               : 0;
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    std::FILE* out = std::tmpfile();
    if (!out)
        return 1;
    int result = copy_record(argv[1], out);
    long written = std::ftell(out);
    std::printf("result=%d written=%ld closes=%d\n", result, written, closes);
    return std::fclose(out) != 0 || close_failed || written < 0 || result < 0 || closes != 1;
}

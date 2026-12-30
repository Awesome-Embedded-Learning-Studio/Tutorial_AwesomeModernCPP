#include <cstdlib>
#include <cstring>
#include <exception>
#include <unistd.h>
extern "C" void callbacks();
struct Trace {
    char name;
    ~Trace() { write(1, &name, 1); }
};
Trace global{'G'};
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    static Trace local{'S'};
    Trace automatic{'A'};
    callbacks();
    const char* mode = argv[1];
    if (!std::strcmp(mode, "return"))
        return 0;
    if (!std::strcmp(mode, "exit"))
        std::exit(0);
    if (!std::strcmp(mode, "_exit"))
        _exit(0);
    if (!std::strcmp(mode, "abort"))
        std::abort();
    if (!std::strcmp(mode, "terminate"))
        std::terminate();
    if (!std::strcmp(mode, "quick_exit"))
        std::quick_exit(0);
    return 1;
}

#include <unistd.h>
extern "C" void mark(const char*);
struct Trace {
    Trace(const char* name) { mark(name); }
};
Trace first("C++ first");
Trace second("C++ second");
#ifdef CUSTOM
extern "C" __attribute__((force_align_arg_pointer, noreturn)) void my_entry() {
    mark("my_entry");
    _exit(0);
}
#else
int main() {
    mark("main");
}
#endif

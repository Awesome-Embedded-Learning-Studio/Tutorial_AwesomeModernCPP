#if !defined(__linux__) || !defined(__x86_64__) || defined(__ILP32__)
#    error This entry uses the Linux x86-64 syscall ABI
#endif
typedef void (*Callback)(void);
typedef void (*Destructor)(void*);
extern Callback __init_array_start[], __init_array_end[];
void* __dso_handle = &__dso_handle;
struct Entry {
    Destructor destroy;
    void* arg;
    Callback plain;
};
static struct Entry handlers[4];
static unsigned count;
int __cxa_atexit(Destructor fn, void* arg, void* dso) {
    (void)dso;
    if (count == 4)
        return -1;
    handlers[count++] = (struct Entry){fn, arg, 0};
    return 0;
}
int atexit(Callback fn) {
    if (count == 4)
        return -1;
    handlers[count++] = (struct Entry){0, 0, fn};
    return 0;
}
void emit(char ch) {
    long result;
    __asm__ volatile("syscall"
                     : "=a"(result)
                     : "0"(1L), "D"(1L), "S"(&ch), "d"(1L)
                     : "rcx", "r11", "memory", "cc");
}
static void goodbye(void) {
    emit('E');
}
__attribute__((noreturn, force_align_arg_pointer)) void my_entry(void) {
    emit('>');
#ifndef SKIP_INIT
    for (Callback* p = __init_array_start; p != __init_array_end; ++p)
        (*p)();
#endif
    int status = atexit(goodbye) != 0;
    emit('M');
    while (count) {
        struct Entry e = handlers[--count];
        if (e.destroy)
            e.destroy(e.arg);
        else
            e.plain();
    }
    emit('\n');
    __asm__ volatile("syscall" ::"a"(60L), "D"((long)status) : "rcx", "r11", "memory", "cc");
    __builtin_unreachable();
}

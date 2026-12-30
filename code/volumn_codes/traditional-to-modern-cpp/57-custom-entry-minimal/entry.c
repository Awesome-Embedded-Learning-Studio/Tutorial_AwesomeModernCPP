#if !defined(__linux__) || !defined(__x86_64__) || defined(__ILP32__)
#    error This entry uses the Linux x86-64 syscall ABI
#endif
#ifdef __cplusplus
extern "C"
#endif
    __attribute__((noreturn, force_align_arg_pointer)) void my_entry(void) {
    static const char msg[] = "entry\n";
    long written;
    __asm__ volatile("syscall"
                     : "=a"(written)
                     : "0"(1L), "D"(1L), "S"(msg), "d"(6L)
                     : "rcx", "r11", "memory", "cc");
    __asm__ volatile("syscall"
                     :
                     : "a"(60L), "D"(written == 6 ? 0L : 1L)
                     : "rcx", "r11", "memory", "cc");
    __builtin_unreachable();
}

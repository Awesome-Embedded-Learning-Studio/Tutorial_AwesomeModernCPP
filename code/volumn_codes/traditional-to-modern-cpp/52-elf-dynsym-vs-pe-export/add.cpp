#ifdef _WIN32
#    define API __declspec(dllexport)
#else
#    define API __attribute__((visibility("default")))
#endif
extern "C" int detail(int a, int b) {
    return a + b;
}
extern "C" API int add(int a, int b) {
    return detail(a, b);
}

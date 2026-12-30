#if defined(_WIN32) && !defined(USE_DEF)
#    define API __declspec(dllexport)
#else
#    define API
#endif
extern "C" API int add(int a, int b) {
    return a + b;
}

#include <cstdio>

namespace pointer {
int f(int* p) {
    if (!p)
        return -1;
    return ++*p;
}
} // namespace pointer

namespace reference {
int f(int& n) {
    return ++n;
}
} // namespace reference

int main() {
    int x = 41, y = 41;
    std::printf("pointer: value=%d absent=%d\n", pointer::f(&x), pointer::f(nullptr));
    std::printf("reference: value=%d\n", reference::f(y));
#ifdef REF_NULL
    reference::f(nullptr);
#elif defined(PTR_MISSING)
    pointer::f();
#elif defined(REF_MISSING)
    reference::f();
#endif
}

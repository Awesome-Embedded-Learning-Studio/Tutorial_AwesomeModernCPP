#include <cstdio>
#include <cstdlib>
#include <new>

struct Reading {
    int value;
    explicit constexpr Reading(int v) : value(v) {}
    constexpr ~Reading() {}
};

#ifdef DEAD_CONSTANT
constexpr int read_dead() {
    Reading r(42);
    Reading* p = &r;
    p->~Reading();
    return p->value;
}
constexpr int result = read_dead();
#endif

int main() {
    auto* owned = new Reading(42);
    std::printf("new: value=%d\n", owned->value);
    delete owned;

    void* slot = std::malloc(sizeof(Reading));
    if (!slot)
        return 1;
    auto* p = ::new (slot) Reading(42);
    std::printf("placement: same=%d value=%d\n", p == slot, p->value);
    p->~Reading();
    std::printf("after: same=%d\n", static_cast<void*>(p) == slot);
#ifdef DEAD_RUNTIME
    // Syntax probe only. There is no live Reading here.
    std::printf("%d\n", p->value);
#endif
    auto* q = ::new (slot) Reading(73);
    std::printf("reused: same=%d value=%d\n", q == slot, q->value);
    q->~Reading();
    std::free(slot);
}

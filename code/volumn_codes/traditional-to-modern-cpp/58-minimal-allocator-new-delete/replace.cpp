#include <cstdio>
#include <cstdlib>
#include <new>
#include <sanitizer/lsan_interface.h>
extern "C" void* allocate(std::size_t);
extern "C" void release(void*);
extern "C" void refuse_once();
void* operator new(std::size_t n) {
    if (void* p = allocate(n))
        return p;
    throw std::bad_alloc{};
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
    return allocate(n);
}
void operator delete(void* p) noexcept {
    release(p);
}
void operator delete(void* p, std::size_t) noexcept {
    release(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept {
    release(p);
}
static int made, destroyed;
struct Item {
    int value = 7;
    Item() noexcept { ++made; }
    ~Item() { ++destroyed; }
};
static void leak_control() {
    (void)new Item;
}
int main(int argc, char**) {
    if (argc > 1) {
        leak_control();
        __lsan_do_leak_check();
        return 0;
    }
    Item* item = new Item;
    std::printf("size=%zu value=%d\n", sizeof *item, item->value);
    delete item;
    refuse_once();
    try {
        delete new Item;
        return 1;
    } catch (const std::bad_alloc&) {
        std::puts("bad_alloc");
    }
    refuse_once();
    Item* p = new (std::nothrow) Item;
    std::printf("nothrow null=%d made=%d destroyed=%d\n", p == nullptr, made, destroyed);
    delete p;
    return made != 1 || destroyed != 1;
}

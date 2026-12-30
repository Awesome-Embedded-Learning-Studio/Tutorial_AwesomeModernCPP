#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>

int main() {
    void* raw = std::malloc(sizeof(std::string));
    if (!raw)
        return 1;
    auto* slot = static_cast<std::string*>(raw);
#ifdef NO_CONSTRUCTION
    // Compile only. No string has been initialized in this storage.
    std::printf("%zu\n", slot->size());
#endif
    try {
        auto* p = ::new (raw) std::string(256, 'a');
        std::printf("placement: object=%zu length=%zu capacity=%zu\n", sizeof *p, p->size(),
                    p->capacity());
#ifndef NO_DESTRUCTION
        std::destroy_at(p);
        auto* q = std::construct_at(slot, 256, 'a');
        std::printf("construct_at: same=%d length=%zu\n", q == slot, q->size());
        std::destroy_at(q);
#else
        (void)slot;
#endif
    } catch (...) {
        std::free(raw);
        throw;
    }
    std::free(raw);
}

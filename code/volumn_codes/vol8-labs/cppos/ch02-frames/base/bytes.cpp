/** @brief Byte operations emitted by Clang in both freestanding address spaces. */
#include <stddef.h>
#include <stdint.h>

extern "C" void* FillBytes(void* target, int value, size_t size) asm("memset");
extern "C" void* RuntimeCopy(void* target, const void* source, size_t size) asm("memcpy");
extern "C" void* RuntimeMove(void* target, const void* source, size_t size) asm("memmove");

void* FillBytes(void* target, int value, size_t size) {
    auto* bytes = static_cast<unsigned char*>(target);
    for (size_t i = 0; i < size; ++i) {
        bytes[i] = static_cast<unsigned char>(value);
    }
    return target;
}

void* RuntimeCopy(void* target, const void* source, size_t size) {
    auto*       output = static_cast<unsigned char*>(target);
    const auto* input  = static_cast<const unsigned char*>(source);
    for (size_t i = 0; i < size; ++i) {
        output[i] = input[i];
    }
    return target;
}

/** @brief The RV64 implementation of std::copy_n calls memmove for byte ranges. */
void* RuntimeMove(void* target, const void* source, size_t size) {
    auto*       output = static_cast<unsigned char*>(target);
    const auto* input  = static_cast<const unsigned char*>(source);
    if (reinterpret_cast<uintptr_t>(output) > reinterpret_cast<uintptr_t>(input)) {
        for (size_t i = size; i > 0; --i) {
            output[i - 1] = input[i - 1];
        }
    } else {
        for (size_t i = 0; i < size; ++i) {
            output[i] = input[i];
        }
    }
    return target;
}

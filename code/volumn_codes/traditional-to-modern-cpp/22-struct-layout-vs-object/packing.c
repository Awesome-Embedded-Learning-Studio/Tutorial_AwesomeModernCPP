/* #pragma pack 和 __attribute__((packed)):去掉 padding,换来未对齐访问 */
#include <stddef.h>
#include <stdio.h>

struct Normal {
    char c;
    int i;
};
#pragma pack(1)
struct Packed {
    char c;
    int i;
};
#pragma pack()

int main(void) {
    printf("Normal: size=%zu i@%zu align=%zu\n", sizeof(struct Normal), offsetof(struct Normal, i),
           _Alignof(struct Normal));
    printf("Packed: size=%zu i@%zu align=%zu\n", sizeof(struct Packed), offsetof(struct Packed, i),
           _Alignof(struct Packed));
    return 0;
}

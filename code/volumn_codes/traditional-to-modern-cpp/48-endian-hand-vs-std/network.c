#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    uint32_t x = 0x12345678u;
    unsigned char wire[4], net[4];
    for (unsigned i = 0; i < 4; ++i)
        wire[i] = (unsigned char)(x >> (24 - 8 * i));
    uint32_t n = htonl(x);
    memcpy(net, &n, 4);
    for (int i = 0; i < 4; i++)
        printf("%02x%c", (unsigned)wire[i], i == 3 ? '\n' : ' ');
    for (int i = 0; i < 4; i++)
        printf("%02x%c", (unsigned)net[i], i == 3 ? '\n' : ' ');
    return memcmp(wire, net, 4) != 0;
}

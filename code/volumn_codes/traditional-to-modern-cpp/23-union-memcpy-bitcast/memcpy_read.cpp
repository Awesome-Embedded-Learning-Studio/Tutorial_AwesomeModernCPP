/* memcpy 读字节:C 和 C++ 都合法,编译器认得 memcpy 的模式 */
#include <cstdio>
#include <cstring>

int main() {
    float f = 1.0f;
    unsigned int u;
    std::memcpy(&u, &f, sizeof u);
    std::printf("float 1.0f bits = 0x%x\n", u);
    return 0;
}

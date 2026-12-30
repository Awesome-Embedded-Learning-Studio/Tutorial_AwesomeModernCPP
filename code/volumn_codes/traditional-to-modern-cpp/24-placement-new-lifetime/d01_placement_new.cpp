// placement new:在一块已有内存上构造对象，手动调析构
// 生存期从构造函数返回开始，到析构函数调用开始结束
#include <cstdio>
#include <new>
#include <string>

struct Tracer {
    std::string name;
    explicit Tracer(const char* n) : name(n) { std::printf("  construct %s\n", name.c_str()); }
    ~Tracer() { std::printf("  destruct  %s\n", name.c_str()); }
};

int main() {
    alignas(Tracer) unsigned char buffer[sizeof(Tracer)]; // 一块原始内存，不是对象
    std::puts("before placement new: buffer is raw storage, no Tracer lives here");

    Tracer* t = new (buffer) Tracer("first"); // 生存期开始
    std::puts("after placement new: a Tracer lives in buffer");

    t->~Tracer(); // 生存期结束
    std::puts("after explicit destructor call: buffer is raw storage again");

    Tracer* t2 = new (buffer) Tracer("second"); // 同一块内存，再来一个
    t2->~Tracer();
    return 0;
}

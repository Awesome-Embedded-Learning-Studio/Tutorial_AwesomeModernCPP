/* 错误写法:用指针把 float* 当 unsigned* 读,严格别名违规,编译器优化后可能是任何值 */
#include <cstdio>

int main() {
    float f = 1.0f;
    unsigned int u = *reinterpret_cast<unsigned int*>(&f); // 未定义行为
    std::printf("float 1.0f bits = 0x%x (UB, may be wrong)\n", u);
    return 0;
}

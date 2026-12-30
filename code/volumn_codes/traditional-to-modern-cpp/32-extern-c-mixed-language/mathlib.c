/* C 库:一个函数,一个全局变量 */
#include "mathlib.h"

int g_calls = 0;

int math_add(int a, int b) {
    ++g_calls;
    return a + b;
}

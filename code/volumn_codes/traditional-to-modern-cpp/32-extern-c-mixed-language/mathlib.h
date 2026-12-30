#ifndef MATHLIB_H
#define MATHLIB_H

/* 标准的 C 头文件写法:C++ 包进来时用 C 的链接约定 */
#ifdef __cplusplus
extern "C" {
#endif

extern int g_calls;
int math_add(int a, int b);

#ifdef __cplusplus
}
#endif

#endif

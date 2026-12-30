#ifndef WIDGET_C_H
#define WIDGET_C_H
/* C 接口:不暴露 Widget 的布局，只给不透明句柄 */
#ifdef __cplusplus
extern "C" {
#endif

typedef struct Widget Widget; /* 不完整类型，调用方不知道 sizeof */

/* 创建:返回堆上的句柄，失败返回 NULL */
Widget* widget_create(int a, int b);

/* 释放:配对 create，NULL 安全 */
void widget_destroy(Widget* w);

/* 方法:第一个参数是句柄，错误用返回值 */
int widget_a(const Widget* w);                      /* 不会失败 */
int widget_get(const Widget* w, int key, int* out); /* 0 成功,-1 空指针,-2 越界 */

#ifdef __cplusplus
}
#endif
#endif

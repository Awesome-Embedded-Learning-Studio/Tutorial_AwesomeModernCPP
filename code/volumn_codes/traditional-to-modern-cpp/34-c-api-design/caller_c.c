/* C 调用方:只认 widget_c.h，不知道 Widget 里有什么 */
#include "widget_c.h"
#include <stdio.h>

int main(void) {
    Widget* w = widget_create(10, 20);
    if (!w) {
        puts("create failed");
        return 1;
    }
    int v = 0;
    int rc = widget_get(w, 1, &v);
    printf("a=%d get(1) rc=%d v=%d\n", widget_a(w), rc, v);
    rc = widget_get(w, 99, &v);
    printf("get(99) rc=%d (out-of-range)\n", rc);
    widget_destroy(w);
    widget_destroy(NULL); /* NULL 安全 */
    return 0;
}

#include <stdio.h>
int main(void) {
#ifdef DEBUG
    puts("trace");
#endif
    puts("done");
}

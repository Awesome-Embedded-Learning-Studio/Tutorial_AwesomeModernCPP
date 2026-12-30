#include <unistd.h>
int main(void) {
    return write(1, "entry\n", 6) == 6 ? 0 : 1;
}

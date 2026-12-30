/* C with Classes 时代的「类」:结构体加函数指针，手动传 this */
#include <stdio.h>

typedef struct Counter {
    int count;
    void (*increment)(struct Counter*);
    int (*get)(struct Counter*);
} Counter;

void counter_increment(Counter* self) {
    self->count++;
}
int counter_get(Counter* self) {
    return self->count;
}

Counter counter_new(void) {
    Counter c = {0, counter_increment, counter_get};
    return c;
}

int main(void) {
    Counter c = counter_new();
    c.increment(&c);
    c.increment(&c);
    printf("count=%d\n", c.get(&c));
    return 0;
}

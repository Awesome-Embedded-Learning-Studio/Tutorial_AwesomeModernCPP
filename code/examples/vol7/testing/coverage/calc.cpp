#include "calc.h"

int clamp(int value, int low, int high) {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

int sum_range(int low, int high) {
    int total = 0;
    for (int i = low; i < high; ++i) {
        total += i;
    }
    return total;
}

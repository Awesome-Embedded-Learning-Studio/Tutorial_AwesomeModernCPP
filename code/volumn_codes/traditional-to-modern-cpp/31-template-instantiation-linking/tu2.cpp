#include "pair.h"
int use_pair_int2() {
    Pair<int> p{3, 4};
    return p.sum();
}
int use_pair_double() {
    Pair<double> p{1.5, 2.5};
    return static_cast<int>(p.sum());
}

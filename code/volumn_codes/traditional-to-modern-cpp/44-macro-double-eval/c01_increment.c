#define SQUARE(x) ((x) * (x))
int bad(int i) {
    return SQUARE(i++);
}

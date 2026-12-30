int main(void) {
    int x = 1, y = 2;
    int* const p = &x;
    p = &y;
    return 0;
}

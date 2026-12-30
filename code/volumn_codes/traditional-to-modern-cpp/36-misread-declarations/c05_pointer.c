void redirect(int* x, int* y) {
    int* const p = x;
    p = y;
    (void)p;
}

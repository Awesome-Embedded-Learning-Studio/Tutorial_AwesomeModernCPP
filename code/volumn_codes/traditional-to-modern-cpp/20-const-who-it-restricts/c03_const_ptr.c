int main(void) {
    int x = 1, y = 2;
    int* const p = &x;
    *p = 10;
    return 0;
}

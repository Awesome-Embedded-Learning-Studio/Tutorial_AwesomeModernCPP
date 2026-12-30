int main(void) {
    int x = 1, y = 2;
    const int* p = &x;
    p = &y;
    return 0;
}

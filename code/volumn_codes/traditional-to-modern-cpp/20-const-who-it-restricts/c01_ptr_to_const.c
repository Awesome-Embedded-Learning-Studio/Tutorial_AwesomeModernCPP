int main(void) {
    int x = 1;
    const int* p = &x;
    *p = 10;
    return 0;
}

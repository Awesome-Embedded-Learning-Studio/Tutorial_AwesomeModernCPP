int main(void) {
    int x = 1;
    const int& r = x;
    r = 10;
    return 0;
}

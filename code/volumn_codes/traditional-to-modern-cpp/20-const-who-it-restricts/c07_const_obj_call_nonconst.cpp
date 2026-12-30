struct W {
    void set(int) {}
};
int main() {
    const W w;
    w.set(1);
    return 0;
}

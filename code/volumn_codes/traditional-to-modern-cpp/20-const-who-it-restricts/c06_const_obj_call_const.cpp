struct W {
    int get() const { return 0; }
};
int main() {
    const W w;
    return w.get();
}

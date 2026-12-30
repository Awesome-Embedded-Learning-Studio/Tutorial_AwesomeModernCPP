struct W {
    void f() {}
    int get() const {
        f();
        return 0;
    }
};
int main() {
    W w;
    return w.get();
}

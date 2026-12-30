struct W {
    int c = 0;
    int get() const {
        ++c;
        return c;
    }
};
int main() {
    W w;
    return w.get();
}

// 两个翻译单元各自实例化同一个模板
template <class T> T twice(T v) {
    return v + v;
}
int use_twice_1() {
    return twice(21);
}

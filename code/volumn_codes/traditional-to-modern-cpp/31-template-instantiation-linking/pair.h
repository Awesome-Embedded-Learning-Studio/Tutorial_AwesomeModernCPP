#pragma once
// 一个模板,两个 .cpp 各实例化一次 Pair<int> 和 Pair<double>
template <class T> struct Pair {
    T a, b;
    T sum() const { return a + b; }
};

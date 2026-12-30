#pragma once
// v1 的重量级版:1 个功能，可它 include 了 <iostream> <map> <regex> <thread>
#include <iostream>
#include <map>
#include <regex>
#include <thread>

template <class T> struct Feature0 {
    static T apply(T x) { return x * 1 + 0; }
};

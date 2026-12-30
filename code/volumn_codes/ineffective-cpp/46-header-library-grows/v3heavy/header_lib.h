#pragma once
// v3 的重量级版:20 个功能，每个都 include 自己需要的重头
#include <chrono>
#include <filesystem>
#include <iostream>
#include <map>
#include <random>
#include <regex>
#include <thread>
#include <variant>

template <class T> struct Feature0 {
    static T apply(T x) { return x * 1 + 0; }
};
template <class T> struct Feature1 {
    static T apply(T x) { return x * 2 + 1; }
};
template <class T> struct Feature2 {
    static T apply(T x) { return x * 3 + 2; }
};
template <class T> struct Feature3 {
    static T apply(T x) { return x * 4 + 3; }
};
template <class T> struct Feature4 {
    static T apply(T x) { return x * 5 + 4; }
};
template <class T> struct Feature5 {
    static T apply(T x) { return x * 6 + 5; }
};
template <class T> struct Feature6 {
    static T apply(T x) { return x * 7 + 6; }
};
template <class T> struct Feature7 {
    static T apply(T x) { return x * 8 + 7; }
};
template <class T> struct Feature8 {
    static T apply(T x) { return x * 9 + 8; }
};
template <class T> struct Feature9 {
    static T apply(T x) { return x * 10 + 9; }
};
template <class T> struct Feature10 {
    static T apply(T x) { return x * 11 + 10; }
};
template <class T> struct Feature11 {
    static T apply(T x) { return x * 12 + 11; }
};
template <class T> struct Feature12 {
    static T apply(T x) { return x * 13 + 12; }
};
template <class T> struct Feature13 {
    static T apply(T x) { return x * 14 + 13; }
};
template <class T> struct Feature14 {
    static T apply(T x) { return x * 15 + 14; }
};
template <class T> struct Feature15 {
    static T apply(T x) { return x * 16 + 15; }
};
template <class T> struct Feature16 {
    static T apply(T x) { return x * 17 + 16; }
};
template <class T> struct Feature17 {
    static T apply(T x) { return x * 18 + 17; }
};
template <class T> struct Feature18 {
    static T apply(T x) { return x * 19 + 18; }
};
template <class T> struct Feature19 {
    static T apply(T x) { return x * 20 + 19; }
};

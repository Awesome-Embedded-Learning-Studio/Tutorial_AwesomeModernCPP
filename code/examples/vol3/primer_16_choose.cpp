// 怎么选：一张表收尾 —— 四种活对五种结构的实测。
// 十万个 int（值 0 到 99999，std::mt19937 种子 42 洗乱后填进五种结构），
// 四种活各做十万次，每种活跑五遍取中位数，格子单位是微秒。
#include <algorithm>
#include <chrono>
#include <deque>
#include <iomanip>
#include <iostream>
#include <list>
#include <map>
#include <numeric>
#include <random>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace {

constexpr int kCount = 100000;
constexpr int kReps = 5;

// 返回五遍结果的中位数，同时把每遍的返回值写进 sink，免得计时循环被优化掉。
template <typename Job> double median_us(const Job& job, long long& sink) {
    std::vector<double> samples;
    samples.reserve(kReps);
    long long last = 0;
    for (int rep = 0; rep < kReps; ++rep) {
        const auto begin = std::chrono::steady_clock::now();
        last = job();
        const auto end = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::micro>(end - begin).count());
    }
    sink += last;
    std::sort(samples.begin(), samples.end());
    return samples[kReps / 2];
}

} // namespace

int main() {
    std::vector<int> values(kCount);
    std::iota(values.begin(), values.end(), 0);
    std::shuffle(values.begin(), values.end(), std::mt19937(42));

    std::vector<int> indices(kCount);
    std::iota(indices.begin(), indices.end(), 0);
    std::shuffle(indices.begin(), indices.end(), std::mt19937(42));

    const std::vector<int> vec(values);
    const std::deque<int> deq(values.begin(), values.end());
    const std::list<int> lst(values.begin(), values.end());
    std::map<int, int> ordered;
    std::unordered_map<int, int> hashed;
    for (int v : values) {
        ordered.emplace(v, v);
        hashed.emplace(v, v);
    }
    const std::map<int, int>& mp = ordered;
    const std::unordered_map<int, int>& um = hashed;

    // 活一：按下标取，随机取十万个下标（种子 42）。
    auto by_index_vector = [&] {
        long long s = 0;
        for (int i : indices)
            s += vec[static_cast<std::size_t>(i)];
        return s;
    };
    auto by_index_deque = [&] {
        long long s = 0;
        for (int i : indices)
            s += deq[static_cast<std::size_t>(i)];
        return s;
    };
    auto by_index_list = [&] {
        long long s = 0;
        for (int i : indices)
            s += *std::next(lst.begin(), i);
        return s;
    };

    // 活二：从头到尾求和，一遍正好十万次访问。
    auto sum_vector = [&] {
        long long s = 0;
        for (int v : vec)
            s += v;
        return s;
    };
    auto sum_deque = [&] {
        long long s = 0;
        for (int v : deq)
            s += v;
        return s;
    };
    auto sum_list = [&] {
        long long s = 0;
        for (int v : lst)
            s += v;
        return s;
    };
    auto sum_map = [&] {
        long long s = 0;
        for (const auto& kv : mp)
            s += kv.second;
        return s;
    };
    auto sum_unordered = [&] {
        long long s = 0;
        for (const auto& kv : um)
            s += kv.second;
        return s;
    };

    // 活三：按值找十万次，关联容器用 find，顺序容器线性扫。
    auto find_vector = [&] {
        long long h = 0;
        for (int v : values)
            if (std::find(vec.begin(), vec.end(), v) != vec.end())
                ++h;
        return h;
    };
    auto find_deque = [&] {
        long long h = 0;
        for (int v : values)
            if (std::find(deq.begin(), deq.end(), v) != deq.end())
                ++h;
        return h;
    };
    auto find_list = [&] {
        long long h = 0;
        for (int v : values)
            if (std::find(lst.begin(), lst.end(), v) != lst.end())
                ++h;
        return h;
    };
    auto find_map = [&] {
        long long h = 0;
        for (int v : values)
            if (mp.find(v) != mp.end())
                ++h;
        return h;
    };
    auto find_unordered = [&] {
        long long h = 0;
        for (int v : values)
            if (um.find(v) != um.end())
                ++h;
        return h;
    };

    // 活四：头部插一个再删一个，重复十万次。
    auto head_vector = [&] {
        std::vector<int> c = vec;
        for (int v : values) {
            c.insert(c.begin(), v);
            c.erase(c.begin());
        }
        return static_cast<long long>(c.size());
    };
    auto head_deque = [&] {
        std::deque<int> c(deq.begin(), deq.end());
        for (int v : values) {
            c.push_front(v);
            c.pop_front();
        }
        return static_cast<long long>(c.size());
    };
    auto head_list = [&] {
        std::list<int> c(lst.begin(), lst.end());
        for (int v : values) {
            c.push_front(v);
            c.pop_front();
        }
        return static_cast<long long>(c.size());
    };

    const long long s1 = by_index_vector();
    std::cout << "数据自检：下标取和=" << s1 << "，vector=" << sum_vector()
              << "，deque=" << sum_deque() << "，list=" << sum_list() << "，map=" << sum_map()
              << "，unordered_map=" << sum_unordered() << "\n";
    std::cout << "命中自检：按值找 vector=" << find_vector() << "，deque=" << find_deque()
              << "，list=" << find_list() << "，map=" << find_map()
              << "，unordered_map=" << find_unordered() << "\n\n";

    long long sink = 0;
    const double t_index_vector = median_us(by_index_vector, sink);
    const double t_index_deque = median_us(by_index_deque, sink);
    const double t_index_list = median_us(by_index_list, sink);
    const double t_sum_vector = median_us(sum_vector, sink);
    const double t_sum_deque = median_us(sum_deque, sink);
    const double t_sum_list = median_us(sum_list, sink);
    const double t_sum_map = median_us(sum_map, sink);
    const double t_sum_unordered = median_us(sum_unordered, sink);
    const double t_find_vector = median_us(find_vector, sink);
    const double t_find_deque = median_us(find_deque, sink);
    const double t_find_list = median_us(find_list, sink);
    const double t_find_map = median_us(find_map, sink);
    const double t_find_unordered = median_us(find_unordered, sink);
    const double t_head_vector = median_us(head_vector, sink);
    const double t_head_deque = median_us(head_deque, sink);
    const double t_head_list = median_us(head_list, sink);
    std::cout << "计时循环校验值（不参与结果，只为防优化）：" << sink << "\n\n";

    std::cout << std::fixed << std::setprecision(1);
    auto row = [&](const char* name, double a, double b, double c, double d) {
        auto cell = [](double v) {
            if (v < 0)
                return std::string("n/a");
            std::ostringstream out;
            out << std::fixed << std::setprecision(1) << v;
            return out.str();
        };
        std::cout << std::setw(18) << std::left << name << std::setw(14) << std::right << cell(a)
                  << std::setw(14) << cell(b) << std::setw(14) << cell(c) << std::setw(14)
                  << cell(d) << "\n";
    };
    std::cout << std::setw(18) << std::left << "结构" << std::setw(14) << std::right << "按下标取"
              << std::setw(14) << "顺序求和" << std::setw(14) << "按值找" << std::setw(14)
              << "头部插删"
              << "\n";
    row("std::vector", t_index_vector, t_sum_vector, t_find_vector, t_head_vector);
    row("std::deque", t_index_deque, t_sum_deque, t_find_deque, t_head_deque);
    row("std::list", t_index_list, t_sum_list, t_find_list, t_head_list);
    row("std::map", -1.0, t_sum_map, t_find_map, -1.0);
    row("std::unordered_map", -1.0, t_sum_unordered, t_find_unordered, -1.0);
    return 0;
}

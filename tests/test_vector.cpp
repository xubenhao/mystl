// array / vector 测试：基本语义 + 与 std 的随机对拍。

#include <mystl/containers/array.hpp>
#include <mystl/containers/vector.hpp>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include "mini_test.hpp"
namespace {
std::mt19937& rng() {
    static std::mt19937 g(42);
    return g;
}
}  // namespace

MT_TEST(array_basic) {
    mystl::array<int, 5> a = {1, 2, 3, 4, 5};  // 聚合初始化
    MT_CHECK_EQ(a.size(), 5u);
    MT_CHECK(!a.empty());
    MT_CHECK_EQ(a.front(), 1);
    MT_CHECK_EQ(a.back(), 5);
    MT_CHECK_EQ(a[2], 3);
    MT_CHECK_EQ(a.at(4), 5);
    bool thrown = false;
    try { a.at(5); } catch (const std::out_of_range&) { thrown = true; }
    MT_CHECK(thrown);
    a.fill(7);
    for (int x : a) MT_CHECK_EQ(x, 7);

    mystl::array<int, 5> b = {7, 7, 7, 7, 7};
    MT_CHECK(a == b);
    b[0] = 8;
    MT_CHECK(b > a);
    MT_CHECK(a != b);
    a.swap(b);
    MT_CHECK_EQ(a[0], 8);

    // data 与迭代器
    int sum = 0;
    for (auto it = a.begin(); it != a.end(); ++it) sum += *it;
    MT_CHECK_EQ(sum, 8 + 7 * 4);
    MT_CHECK_EQ(*a.data(), 8);
    // 反向迭代
    MT_CHECK_EQ(*a.rbegin(), a[4]);
}

MT_TEST(vector_basic) {
    mystl::vector<int> v;
    MT_CHECK(v.empty());
    MT_CHECK_EQ(v.capacity(), 0u);
    for (int i = 0; i < 100; ++i) v.push_back(i);
    MT_CHECK_EQ(v.size(), 100u);
    MT_CHECK(v.capacity() >= 100);
    for (int i = 0; i < 100; ++i) MT_CHECK_EQ(v[i], i);
    MT_CHECK_EQ(v.front(), 0);
    MT_CHECK_EQ(v.back(), 99);
    // 迭代器遍历
    int sum = 0;
    for (int x : v) sum += x;
    MT_CHECK_EQ(sum, 4950);
    // at 越界
    bool thrown = false;
    try { v.at(100); } catch (const std::out_of_range&) { thrown = true; }
    MT_CHECK(thrown);
    // reserve / shrink_to_fit
    mystl::vector<int> r;
    r.reserve(1000);
    MT_CHECK_EQ(r.capacity(), 1000u);
    for (int i = 0; i < 10; ++i) r.push_back(i);
    r.shrink_to_fit();
    MT_CHECK_EQ(r.capacity(), 10u);
    MT_CHECK_EQ(r.size(), 10u);
    MT_CHECK_EQ(r[9], 9);
}

MT_TEST(vector_insert_erase) {
    mystl::vector<int> v = {1, 2, 3, 4, 5};
    // 单点插入（中间）
    auto it = v.insert(v.begin() + 2, 99);
    MT_CHECK_EQ(*it, 99);
    MT_CHECK_EQ(v.size(), 6u);
    MT_CHECK_EQ(v[2], 99);
    MT_CHECK_EQ(v[3], 3);
    // 头部插入（触发容量充足的分支）
    v.insert(v.begin(), 0);
    MT_CHECK_EQ(v[0], 0);
    MT_CHECK_EQ(v.size(), 7u);
    // 填充插入
    v.insert(v.begin() + 3, 3, 7);
    MT_CHECK_EQ(v.size(), 10u);
    MT_CHECK_EQ(v[3], 7);
    MT_CHECK_EQ(v[5], 7);
    // 区间插入
    mystl::vector<int> src = {100, 200};
    v.insert(v.end(), src.begin(), src.end());
    MT_CHECK_EQ(v.size(), 12u);
    MT_CHECK_EQ(v[10], 100);
    MT_CHECK_EQ(v[11], 200);
    // 单点擦除
    v.erase(v.begin());
    MT_CHECK_EQ(v[0], 1);
    MT_CHECK_EQ(v.size(), 11u);
    // 区间擦除
    v.erase(v.begin() + 1, v.begin() + 4);
    MT_CHECK_EQ(v.size(), 8u);
    MT_CHECK_EQ(v[0], 1);
    MT_CHECK_EQ(v[1], 7);
    v.clear();
    MT_CHECK(v.empty());
}

MT_TEST(vector_non_trivial_type) {
    mystl::vector<std::string> v;
    v.push_back("hello");
    v.emplace_back(5, 'x');
    v.emplace(v.begin(), "front");
    MT_CHECK_EQ(v.size(), 3u);
    MT_CHECK_EQ(v[0], "front");
    MT_CHECK_EQ(v[1], "hello");
    MT_CHECK_EQ(v[2], "xxxxx");
    // 触发多次扩容（移动构造路径）
    for (int i = 0; i < 500; ++i) v.push_back(std::string("item") + std::to_string(i));
    MT_CHECK_EQ(v.size(), 503u);
    MT_CHECK_EQ(v[0], "front");
    MT_CHECK_EQ(v[502], "item499");
    v.erase(v.begin(), v.begin() + 3);
    MT_CHECK_EQ(v[0], "item0");
    mystl::vector<std::string> copy = v;
    MT_CHECK(copy == v);
    mystl::vector<std::string> moved = mystl::move(copy);
    MT_CHECK(moved == v);
}

MT_TEST(vector_diff_std) {
    mystl::vector<int> a;
    std::vector<int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> val(0, 1000000);
    for (int step = 0; step < 30000; ++step) {
        int op = dist(rng());
        if (op < 35) {
            int v = val(rng());
            a.push_back(v); b.push_back(v);
        } else if (op < 50 && !a.empty()) {
            a.pop_back(); b.pop_back();
        } else if (op < 65) {
            size_t pos = a.empty() ? 0 : static_cast<size_t>(dist(rng())) % (a.size() + 1);
            int v = val(rng());
            a.insert(a.begin() + pos, v);
            b.insert(b.begin() + pos, v);
        } else if (op < 75 && !a.empty()) {
            size_t pos = static_cast<size_t>(dist(rng())) % a.size();
            a.erase(a.begin() + pos);
            b.erase(b.begin() + pos);
        } else if (op < 85) {
            size_t n = static_cast<size_t>(dist(rng())) * 3;
            a.resize(n); b.resize(n);
        } else if (op < 90) {
            // 填充插入
            size_t pos = a.empty() ? 0 : static_cast<size_t>(dist(rng())) % (a.size() + 1);
            int v = val(rng());
            a.insert(a.begin() + pos, 3, v);
            b.insert(b.begin() + pos, 3, v);
        } else if (op < 95 && !a.empty()) {
            MT_CHECK_EQ(a.front(), b.front());
            MT_CHECK_EQ(a.back(), b.back());
        } else {
            a.clear(); b.clear();
        }
        MT_CHECK_EQ(a.size(), b.size());
    }
    MT_CHECK(a.size() == b.size());
    MT_CHECK(mystl::equal(a.begin(), a.end(), b.begin()));
}

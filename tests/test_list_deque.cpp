// list / deque 测试：基本语义 + splice/sort/merge + 与 std 的随机对拍。

#include <mystl/containers/deque.hpp>
#include <mystl/containers/list.hpp>
#include <deque>
#include <list>
#include <random>
#include <string>
#include "mini_test.hpp"

namespace {
std::mt19937& rng_ld() {
    static std::mt19937 g(7);
    return g;
}

template <class L1, class L2>
bool same_seq(const L1& a, const L2& b) {
    if (a.size() != b.size()) return false;
    return mystl::equal(a.begin(), a.end(), b.begin());
}
}  // namespace

// ------------------------------------------------------------------ list
MT_TEST(list_basic) {
    mystl::list<int> l;
    MT_CHECK(l.empty());
    l.push_back(2);
    l.push_front(1);
    l.push_back(3);
    MT_CHECK_EQ(l.size(), 3u);
    MT_CHECK_EQ(l.front(), 1);
    MT_CHECK_EQ(l.back(), 3);
    auto it = l.begin();
    ++it;
    l.insert(it, 99);  // 1, 99, 2, 3
    MT_CHECK_EQ(l.size(), 4u);
    MT_CHECK_EQ(*++l.begin(), 99);

    l.erase(it);  // 删除 2
    MT_CHECK_EQ(l.size(), 3u);

    l.pop_front();
    l.pop_back();
    MT_CHECK_EQ(l.size(), 1u);
    MT_CHECK_EQ(l.front(), 99);
}

MT_TEST(list_splice) {
    mystl::list<int> a = {1, 2, 3};
    mystl::list<int> b = {10, 20, 30};
    // 整表 splice：O(1)
    auto it = a.begin();
    ++it;  // 指向 2
    a.splice(it, b);
    MT_CHECK_EQ(a.size(), 6u);
    MT_CHECK(b.empty());
    int expect1[] = {1, 10, 20, 30, 2, 3};
    MT_CHECK(mystl::equal(a.begin(), a.end(), expect1));
    // 单元素 splice
    mystl::list<int> c = {100, 200};
    auto sit = c.begin();
    ++sit;  // 200
    a.splice(a.begin(), c, sit);
    MT_CHECK_EQ(a.size(), 7u);
    MT_CHECK_EQ(c.size(), 1u);
    MT_CHECK_EQ(a.front(), 200);

    // 区间 splice
    mystl::list<int> d = {1, 2, 3, 4, 5};
    auto f = d.begin();
    auto t = d.begin();
    mystl::advance(f, 1);
    mystl::advance(t, 4);  // [2,3,4]
    mystl::list<int> e;
    e.splice(e.end(), d, f, t);
    MT_CHECK_EQ(e.size(), 3u);
    MT_CHECK_EQ(d.size(), 2u);
    MT_CHECK_EQ(e.front(), 2);
    MT_CHECK_EQ(d.front(), 1);
    MT_CHECK_EQ(d.back(), 5);
}

MT_TEST(list_sort_merge_unique_reverse) {
    mystl::list<int> l;
    std::uniform_int_distribution<int> val(0, 999);
    for (int i = 0; i < 1000; ++i) l.push_back(val(rng_ld()));
    l.sort();
    MT_CHECK_EQ(l.size(), 1000u);
    int prev = -1;
    for (int x : l) {
        MT_CHECK(x >= prev);
        prev = x;
    }

    // merge 两个有序表
    mystl::list<int> a = {1, 3, 5, 7};
    mystl::list<int> b = {2, 4, 6, 8, 9};
    a.merge(b);
    MT_CHECK(b.empty());
    MT_CHECK_EQ(a.size(), 9u);
    int prev2 = 0;
    for (int x : a) {
        MT_CHECK(x > prev2);
        prev2 = x;
    }

    // unique
    mystl::list<int> u = {1, 1, 2, 2, 2, 3, 1, 1};
    u.unique();
    int expect_u[] = {1, 2, 3, 1};
    MT_CHECK(mystl::equal(u.begin(), u.end(), expect_u));

    // remove / reverse
    mystl::list<int> r = {1, 2, 3, 2, 4, 2};
    r.remove(2);
    int expect_r[] = {1, 3, 4};
    MT_CHECK(mystl::equal(r.begin(), r.end(), expect_r));
    r.reverse();
    int expect_rr[] = {4, 3, 1};
    MT_CHECK(mystl::equal(r.begin(), r.end(), expect_rr));
}

MT_TEST(list_diff_std) {
    mystl::list<int> a;
    std::list<int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> val(0, 1000000);
    for (int step = 0; step < 20000; ++step) {
        int op = dist(rng_ld());
        if (op < 25) {
            int v = val(rng_ld());
            a.push_back(v); b.push_back(v);
        } else if (op < 50) {
            int v = val(rng_ld());
            a.push_front(v); b.push_front(v);
        } else if (op < 60 && !a.empty()) {
            a.pop_back(); b.pop_back();
        } else if (op < 70 && !a.empty()) {
            a.pop_front(); b.pop_front();
        } else if (op < 85) {
            size_t pos = a.empty() ? 0 : static_cast<size_t>(dist(rng_ld())) % (a.size() + 1);
            auto ia = a.begin(); mystl::advance(ia, (std::ptrdiff_t)pos);
            auto ib = b.begin(); std::advance(ib, pos);
            int v = val(rng_ld());
            a.insert(ia, v); b.insert(ib, v);
        } else if (op < 95 && !a.empty()) {
            size_t pos = static_cast<size_t>(dist(rng_ld())) % a.size();
            auto ia = a.begin(); mystl::advance(ia, (std::ptrdiff_t)pos);
            auto ib = b.begin(); std::advance(ib, pos);
            a.erase(ia); b.erase(ib);
        } else {
            a.reverse(); b.reverse();
        }
        MT_CHECK_EQ(a.size(), b.size());
    }
    MT_CHECK(same_seq(a, b));
}

// ------------------------------------------------------------------ deque
MT_TEST(deque_basic) {
    mystl::deque<int> d;
    for (int i = 0; i < 100; ++i) d.push_back(i);
    for (int i = 0; i < 100; ++i) d.push_front(-1 - i);
    MT_CHECK_EQ(d.size(), 200u);
    MT_CHECK_EQ(d.front(), -100);
    MT_CHECK_EQ(d.back(), 99);
    for (int i = 0; i < 200; ++i) MT_CHECK_EQ(d[i], i - 100);
    // 双端 pop
    for (int i = 0; i < 50; ++i) { d.pop_front(); d.pop_back(); }
    MT_CHECK_EQ(d.size(), 100u);
    MT_CHECK_EQ(d.front(), -50);
    MT_CHECK_EQ(d.back(), 49);
    // 迭代器算术与跨 chunk 遍历
    int sum = 0;
    for (int x : d) sum += x;
    int expect = 0;
    for (int i = -50; i < 50; ++i) expect += i;
    MT_CHECK_EQ(sum, expect);
    auto it = d.begin() + 37;
    MT_CHECK_EQ(*it, -13);
    it -= 37;
    MT_CHECK_EQ(*it, -50);  // 回到头部
    MT_CHECK_EQ(d.end() - d.begin(), 100);
}

MT_TEST(deque_insert_erase) {
    mystl::deque<int> d;
    for (int i = 0; i < 10; ++i) d.push_back(i);
    // 头部/尾部 insert
    d.insert(d.begin(), 100);
    d.insert(d.end(), 200);
    MT_CHECK_EQ(d.front(), 100);
    MT_CHECK_EQ(d.back(), 200);
    MT_CHECK_EQ(d.size(), 12u);
    // 中段 insert（靠前 -> 搬移前段）
    // 当前 d = [100, 0..9, 200]，在 index 3 插入 55 -> [100, 0, 1, 55, 2, ...]
    auto it = d.insert(d.begin() + 3, 55);
    MT_CHECK_EQ(*it, 55);
    MT_CHECK_EQ(d.size(), 13u);
    MT_CHECK_EQ(d[2], 1);
    MT_CHECK_EQ(d[4], 2);
    // 中段 erase（删除 55，回到 [100, 0..9, 200]）
    d.erase(d.begin() + 3);
    MT_CHECK_EQ(d.size(), 12u);
    MT_CHECK_EQ(d[3], 2);
    // 区间 erase（跨 chunk）
    // 当前 d = [100, 0..9, 200]（12 个元素），此后 push 0..499，
    // 故 d[k] = k - 12（k >= 12）。
    for (int i = 0; i < 500; ++i) d.push_back(i);
    size_t before = d.size();
    d.erase(d.begin() + 5, d.begin() + 305);
    MT_CHECK_EQ(d.size(), before - 300);
    MT_CHECK_EQ(d[4], 3);  // 原 d[4] = 3（d[1..10] = 0..9）
    MT_CHECK_EQ(d[5], 293);  // 原 d[305] = 305 - 12
}

MT_TEST(deque_diff_std) {
    mystl::deque<int> a;
    std::deque<int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> val(0, 1000000);
    for (int step = 0; step < 30000; ++step) {
        int op = dist(rng_ld());
        if (op < 25) {
            int v = val(rng_ld());
            a.push_back(v); b.push_back(v);
        } else if (op < 50) {
            int v = val(rng_ld());
            a.push_front(v); b.push_front(v);
        } else if (op < 62 && !a.empty()) {
            a.pop_back(); b.pop_back();
        } else if (op < 74 && !a.empty()) {
            a.pop_front(); b.pop_front();
        } else if (op < 84 && !a.empty()) {
            size_t pos = static_cast<size_t>(dist(rng_ld())) % a.size();
            MT_CHECK_EQ(a[pos], b[pos]);
            int v = val(rng_ld());
            a[pos] = v; b[pos] = v;
        } else if (op < 92) {
            size_t pos = a.empty() ? 0 : static_cast<size_t>(dist(rng_ld())) % (a.size() + 1);
            int v = val(rng_ld());
            a.insert(a.begin() + (std::ptrdiff_t)pos, v);
            b.insert(b.begin() + (std::ptrdiff_t)pos, v);
        } else if (op < 97 && !a.empty()) {
            size_t pos = static_cast<size_t>(dist(rng_ld())) % a.size();
            a.erase(a.begin() + (std::ptrdiff_t)pos);
            b.erase(b.begin() + (std::ptrdiff_t)pos);
        } else {
            a.clear(); b.clear();
        }
        MT_CHECK_EQ(a.size(), b.size());
    }
    MT_CHECK(a.size() == b.size());
    MT_CHECK(mystl::equal(a.begin(), a.end(), b.begin()));
}

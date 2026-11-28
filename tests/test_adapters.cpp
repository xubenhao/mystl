// 适配器测试：stack / queue / priority_queue。
#include <mystl/containers/list.hpp>
#include <mystl/containers/priority_queue.hpp>
#include <mystl/containers/queue.hpp>
#include <mystl/containers/stack.hpp>
#include <mystl/containers/vector.hpp>
#include <algorithm>
#include <functional>
#include <queue>
#include <random>
#include <stack>

#include "mini_test.hpp"

namespace {
std::mt19937& rng_ad() {
    static std::mt19937 g(99);
    return g;
}
}  // namespace

MT_TEST(stack_basic_and_diff) {
    mystl::stack<int> a;
    std::stack<int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> val(0, 1000000);
    MT_CHECK(a.empty());
    for (int step = 0; step < 20000; ++step) {
        if (dist(rng_ad()) < 60 || a.empty()) {
            int v = val(rng_ad());
            a.push(v); b.push(v);
        } else {
            MT_CHECK_EQ(a.top(), b.top());
            a.pop(); b.pop();
        }
        MT_CHECK_EQ(a.size(), b.size());
        MT_CHECK_EQ(a.empty(), b.empty());
    }
    while (!a.empty()) {
        MT_CHECK_EQ(a.top(), b.top());
        a.pop(); b.pop();
    }
}

MT_TEST(stack_custom_container) {
    // 底层容器可替换为 vector / list
    mystl::stack<int, mystl::vector<int>> sv;
    mystl::stack<int, mystl::list<int>> sl;
    for (int i = 0; i < 100; ++i) { sv.push(i); sl.push(i); }
    while (!sv.empty()) {
        MT_CHECK_EQ(sv.top(), sl.top());
        sv.pop(); sl.pop();
    }
}

MT_TEST(queue_basic_and_diff) {
    mystl::queue<int> a;
    std::queue<int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> val(0, 1000000);
    for (int step = 0; step < 20000; ++step) {
        if (dist(rng_ad()) < 55 || a.empty()) {
            int v = val(rng_ad());
            a.push(v); b.push(v);
        } else {
            MT_CHECK_EQ(a.front(), b.front());
            MT_CHECK_EQ(a.back(), b.back());
            a.pop(); b.pop();
        }
        MT_CHECK_EQ(a.size(), b.size());
    }
    while (!a.empty()) {
        MT_CHECK_EQ(a.front(), b.front());
        a.pop(); b.pop();
    }
}

MT_TEST(priority_queue_basic) {
    mystl::priority_queue<int> pq;
    std::uniform_int_distribution<int> val(0, 1000000);
    std::vector<int> ref;
    for (int i = 0; i < 5000; ++i) {
        int v = val(rng_ad());
        pq.push(v);
        ref.push_back(v);
    }
    MT_CHECK_EQ(pq.size(), 5000u);

    // 弹出序列应非递增，且为原序列的排列
    std::sort(ref.begin(), ref.end(), std::greater<int>());
    int prev = 1000001;
    size_t i = 0;
    while (!pq.empty()) {
        int t = pq.top();
        MT_CHECK(t <= prev);
        MT_CHECK_EQ(t, ref[i++]);
        prev = t;
        pq.pop();
    }
}

MT_TEST(priority_queue_custom_compare) {
    // 小顶堆
    mystl::priority_queue<int, mystl::vector<int>, mystl::greater<int>> pq;
    std::uniform_int_distribution<int> val(0, 1000000);
    int mn = 1000001;
    for (int i = 0; i < 1000; ++i) {
        int v = val(rng_ad());
        mn = mystl::min(mn, v);
        pq.push(v);
    }
    MT_CHECK_EQ(pq.top(), mn);
    int prev = -1;
    while (!pq.empty()) {
        MT_CHECK(pq.top() >= prev);
        prev = pq.top();
        pq.pop();
    }
}

MT_TEST(priority_queue_range_ctor) {
    // 区间构造：O(n) 建堆
    mystl::vector<int> v = {5, 1, 9, 3, 7, 2, 8};
    mystl::priority_queue<int> pq(v.begin(), v.end());
    MT_CHECK_EQ(pq.size(), 7u);
    MT_CHECK_EQ(pq.top(), 9);
    pq.pop();
    MT_CHECK_EQ(pq.top(), 8);
}

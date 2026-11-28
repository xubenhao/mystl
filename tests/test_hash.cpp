// 哈希容器测试：hashmap/hashset/multihashmap/multihashset + 与 std 对拍。

#include <mystl/containers/hashmap.hpp>
#include <mystl/containers/multihashmap.hpp>

#include <algorithm>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "mini_test.hpp"

namespace {
std::mt19937& rng_h() {
    static std::mt19937 g(2024);
    return g;
}

// 把哈希容器内容排序后对比（无序容器不能直接按迭代序比）。
template <class M1, class M2>
bool same_map(const M1& a, const M2& b) {
    if (a.size() != b.size()) return false;
    for (const auto& e : a) {
        auto it = b.find(e.first);
        if (it == b.end() || !(it->second == e.second)) return false;
    }
    return true;
}

// 验证尺寸一致，键一致
template <class S1, class S2>
bool same_set(const S1& a, const S2& b) {
    if (a.size() != b.size()) return false;
    for (const auto& e : a)
        if (!b.count(e)) return false;
    return true;
}
}  // namespace

MT_TEST(hashmap_basic) {
    mystl::hashmap<std::string, int> m;
    MT_CHECK(m.empty());
    m["one"] = 1;
    m["two"] = 2;
    m.emplace("three", 3);
    auto r = m.insert({"two", 22});
    MT_CHECK(!r.second);            // 重复键插入失败
    MT_CHECK_EQ(r.first->second, 2);
    MT_CHECK_EQ(m.size(), 3u);
    MT_CHECK_EQ(m.at("one"), 1);
    MT_CHECK_EQ(m["two"], 2);

    bool thrown = false;
    try { m.at("missing"); } catch (const std::out_of_range&) { thrown = true; }
    MT_CHECK(thrown);

    MT_CHECK(m.contains("three"));
    MT_CHECK(!m.contains("four"));
    MT_CHECK_EQ(m.count("one"), 1u);
    MT_CHECK_EQ(m.count("nope"), 0u);

    m["two"] = 20;
    MT_CHECK_EQ(m["two"], 20);

    MT_CHECK_EQ(m.erase("one"), 1u);
    MT_CHECK_EQ(m.erase("one"), 0u);
    MT_CHECK_EQ(m.size(), 2u);
    // 迭代
    int sum = 0;
    for (const auto& e : m) sum += e.second;
    MT_CHECK_EQ(sum, 23);
}

MT_TEST(hashmap_rehash_and_reserve) {
    mystl::hashmap<int, int> m;
    size_t b0 = m.bucket_count();
    for (int i = 0; i < 10000; ++i) m.emplace(i, i * 2);
    MT_CHECK_EQ(m.size(), 10000u);
    MT_CHECK(m.bucket_count() > b0);
    MT_CHECK(m.load_factor() <= m.max_load_factor() + 0.0001f);
    for (int i = 0; i < 10000; ++i) MT_CHECK_EQ(m[i], i * 2);
    mystl::hashmap<int, int> m2;
    m2.reserve(5000);
    size_t bc = m2.bucket_count();
    for (int i = 0; i < 5000; ++i) m2.emplace(i, i);
    MT_CHECK_EQ(m2.bucket_count(), bc);  // reserve 后不应再 rehash
}

MT_TEST(hashmap_diff_std) {
    mystl::hashmap<int, int> a;
    std::unordered_map<int, int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> key(0, 2000);
    for (int step = 0; step < 50000; ++step) {
        // 用引擎产生一个范围[0,99]内随机整数
        int op = dist(rng_h());
        // 用引擎产生一个范围[0,2000]内随机数
        int k = key(rng_h());
        if (op < 45) {
            a[k] = step;
            b[k] = step;
        } else if (op < 70) {
            a.insert({k, step});
            b.insert({k, step});
        } else if (op < 90) {
            MT_CHECK_EQ(a.erase(k), b.erase(k));
        } else {
            auto ia = a.find(k);
            auto ib = b.find(k);
            MT_CHECK_EQ(ia != a.end(), ib != b.end());
            if (ia != a.end()) MT_CHECK_EQ(ia->second, ib->second);
        }
        if (step % 997 == 0) MT_CHECK_EQ(a.size(), b.size());
    }
    MT_CHECK(same_map(a, b));
}

MT_TEST(hashset_diff_std) {
    mystl::hashset<int> a;
    std::unordered_set<int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> key(0, 3000);
    for (int step = 0; step < 40000; ++step) {
        int op = dist(rng_h());
        int k = key(rng_h());
        if (op < 55) {
            auto ra = a.insert(k);
            auto rb = b.insert(k);
            MT_CHECK_EQ(ra.second, rb.second);
        } else if (op < 85) {
            MT_CHECK_EQ(a.erase(k), b.erase(k));
        } else {
            MT_CHECK_EQ(a.contains(k), b.count(k) > 0);
        }
        if (step % 991 == 0) MT_CHECK_EQ(a.size(), b.size());
    }
    MT_CHECK(same_set(a, b));
}

MT_TEST(multihashmap_basic) {
    mystl::multihashmap<int, std::string> m;
    m.insert({1, "a"});
    m.insert({1, "b"});
    m.insert({1, "c"});
    m.insert({2, "x"});
    MT_CHECK_EQ(m.size(), 4u);
    MT_CHECK_EQ(m.count(1), 3u);
    MT_CHECK_EQ(m.count(2), 1u);
    MT_CHECK_EQ(m.count(3), 0u);
    // equal_range：等价元素完整且连续
    auto range = m.equal_range(1);
    int cnt = 0;
    std::vector<std::string> vals;
    for (auto it = range.first; it != range.second; ++it) {
        MT_CHECK_EQ(it->first, 1);
        vals.push_back(it->second);
        ++cnt;
    }
    MT_CHECK_EQ(cnt, 3);
    MT_CHECK(std::find(vals.begin(), vals.end(), "a") != vals.end());
    MT_CHECK(std::find(vals.begin(), vals.end(), "b") != vals.end());
    MT_CHECK(std::find(vals.begin(), vals.end(), "c") != vals.end());
    // erase(key) 删除整个等价区间
    MT_CHECK_EQ(m.erase(1), 3u);
    MT_CHECK_EQ(m.count(1), 0u);
    MT_CHECK_EQ(m.size(), 1u);
    MT_CHECK_EQ(m.find(2)->second, "x");
}

MT_TEST(multihashset_basic) {
    mystl::multihashset<int> s;
    for (int i = 0; i < 5; ++i) s.insert(7);
    s.insert(8);
    MT_CHECK_EQ(s.size(), 6u);
    MT_CHECK_EQ(s.count(7), 5u);
    auto range = s.equal_range(7);
    MT_CHECK_EQ(mystl::distance(range.first, range.second), 5);
    MT_CHECK_EQ(s.erase(7), 5u);
    MT_CHECK_EQ(s.size(), 1u);
}

MT_TEST(multihashmap_diff_std) {
    mystl::multihashmap<int, int> a;
    std::unordered_multimap<int, int> b;
    std::uniform_int_distribution<int> dist(0, 99);
    std::uniform_int_distribution<int> key(0, 500);  // 小键空间，制造大量重复
    for (int step = 0; step < 40000; ++step) {
        int op = dist(rng_h());
        int k = key(rng_h());
        if (op < 55) {
            a.insert({k, step});
            b.insert({k, step});
        } else if (op < 75) {
            MT_CHECK_EQ(a.erase(k), b.erase(k));
        } else if (op < 90) {
            MT_CHECK_EQ(a.count(k), b.count(k));
        } else {
            // 单点删除：双方删一个等价元素
            auto ia = a.find(k);
            auto ib = b.find(k);
            MT_CHECK_EQ(ia != a.end(), ib != b.end());
            if (ia != a.end()) { a.erase(ia); b.erase(ib); }
        }
        if (step % 977 == 0) MT_CHECK_EQ(a.size(), b.size());
    }
    // 最终校验：每个键的重复次数一致
    MT_CHECK_EQ(a.size(), b.size());
    for (int k = 0; k <= 500; ++k) MT_CHECK_EQ(a.count(k), b.count(k));
}

MT_TEST(hashmap_string_keys) {
    mystl::hashmap<std::string, int> m;
    std::vector<std::string> keys;
    for (int i = 0; i < 5000; ++i) keys.push_back("key_" + std::to_string(i * 37 % 1000));
    for (auto& k : keys) ++m[k];
    MT_CHECK_EQ(m.size(), 1000u);
    int total = 0;
    for (const auto& e : m) total += e.second;
    MT_CHECK_EQ(total, 5000);
    MT_CHECK_EQ(m["key_0"], 5);
    MT_CHECK_EQ(m["key_37"], 5);
}

MT_TEST(hashmap_custom_hash) {
    // 糟糕哈希（全部同桶）：验证正确性不退化
    struct BadHash {
        std::size_t operator()(int) const { return 42; }
    };
    mystl::hashmap<int, int, BadHash> m;
    for (int i = 0; i < 1000; ++i) m.emplace(i, i);
    MT_CHECK_EQ(m.size(), 1000u);
    for (int i = 0; i < 1000; ++i) MT_CHECK_EQ(m[i], i);
    for (int i = 0; i < 1000; i += 2) m.erase(i);
    MT_CHECK_EQ(m.size(), 500u);
    for (int i = 1; i < 1000; i += 2) MT_CHECK_EQ(m[i], i);
}

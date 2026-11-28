// 无锁队列：单线程功能 + 并发压测（顺序性、无丢失、无重复、无损坏）。
#include <atomic>
#include <cstdint>
#include <numeric>
#include <string>
#include <thread>
#include <vector>
#include "mini_test.hpp"
#include "mystl/concurrent/mpsc_queue.hpp"
#include "mystl/concurrent/spsc_queue.hpp"
namespace {

// ---------------------------------------------------------------- SPSC 功能
MT_TEST(spsc_basic) {
    mystl::spsc_queue<int> q(4);  // 单调索引：容量全部可用，第 5 个才失败
    MT_CHECK(q.empty());
    MT_CHECK_EQ(q.capacity(), 4u);
    MT_CHECK(q.try_push(1));
    MT_CHECK(q.try_push(2));
    MT_CHECK(q.try_push(3));
    MT_CHECK(q.try_push(4));
    MT_CHECK(!q.try_push(5));  // 满

    int v = 0;
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 1);
    MT_CHECK(q.try_push(5));  // 腾出位置后可再入
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 2);
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 3);
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 4);
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 5);
    MT_CHECK(!q.try_pop(v));  // 空
}

MT_TEST(spsc_non_pow2_and_string) {
    mystl::spsc_queue<std::string> q(5);  // 向上取整到 8
    MT_CHECK_EQ(q.capacity(), 8u);
    for (int i = 0; i < 7; ++i) MT_CHECK(q.try_push("s" + std::to_string(i)));
    for (int round = 0; round < 100; ++round) {  // 回绕复用
        std::string s;
        MT_CHECK(q.try_pop(s));
        MT_CHECK(q.try_push("x"));
    }
}

MT_TEST(spsc_move_only) {
    mystl::spsc_queue<std::unique_ptr<int>> q(8);
    MT_CHECK(q.try_emplace(new int(42)));
    std::unique_ptr<int> p;
    MT_CHECK(q.try_pop(p));
    MT_CHECK(p && *p == 42);
}

// ---------------------------------------------------------------- SPSC 并发
MT_TEST(spsc_concurrent_order_integrity) {
    // 顺序性 + 完整性：消费者必须收到 0..N-1 的严格递增序列。
    constexpr std::int64_t N = 2000000;
    mystl::spsc_queue<std::int64_t> q(1024);
    std::atomic<bool> fail{false};
    std::thread producer([&] {
        for (std::int64_t i = 0; i < N; ++i)
            while (!q.try_push(i)) std::this_thread::yield();
    });
    std::thread consumer([&] {
        std::int64_t expect = 0, v;
        while (expect < N) {
            if (q.try_pop(v)) {
                if (v != expect) fail.store(true);
                ++expect;
            } else {
                std::this_thread::yield();
            }
        }
    });
    producer.join();
    consumer.join();
    MT_CHECK(!fail.load());
}

// ---------------------------------------------------------------- MPSC 功能
MT_TEST(mpsc_basic) {
    mystl::mpsc_queue<int> q;
    MT_CHECK(q.empty());
    q.push(1);
    q.push(2);
    q.emplace(3);
    MT_CHECK(!q.empty());
    int v = 0;
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 1);
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 2);
    MT_CHECK(q.try_pop(v));
    MT_CHECK_EQ(v, 3);
    MT_CHECK(!q.try_pop(v));
    MT_CHECK(q.empty());
}

MT_TEST(mpsc_string_and_move_only) {
    mystl::mpsc_queue<std::string> q;
    q.push("hello");
    q.emplace(5, 'x');
    std::string s;
    MT_CHECK(q.try_pop(s));
    MT_CHECK(s == "hello");
    MT_CHECK(q.try_pop(s));
    MT_CHECK(s == "xxxxx");
    mystl::mpsc_queue<std::unique_ptr<int>> qm;
    qm.emplace(new int(7));
    std::unique_ptr<int> p;
    MT_CHECK(qm.try_pop(p));
    MT_CHECK(p && *p == 7);
}

// ---------------------------------------------------------------- MPSC 并发
MT_TEST(mpsc_concurrent_no_loss_no_dup) {
    // 4 生产者 x 25 万元素：消费者按生产者分桶校验
    // 每个生产者的序列严格递增（FIFO 按生产者保持），且总数恰好。
    constexpr int PRODUCERS = 4;
    constexpr std::int64_t PER = 250000;
    mystl::mpsc_queue<std::int64_t> q;
    std::atomic<bool> fail{false};
    std::atomic<int> done{0};
    std::vector<std::thread> ps;
    for (int p = 0; p < PRODUCERS; ++p) {
        ps.emplace_back([&, p] {
            // 编码：高 8 位生产者号，低 56 位序号
            for (std::int64_t i = 0; i < PER; ++i)
                q.push((static_cast<std::int64_t>(p) << 56) | i);
            done.fetch_add(1);
        });
    }
    std::int64_t last[PRODUCERS];
    for (int i = 0; i < PRODUCERS; ++i) last[i] = -1;
    std::int64_t count[PRODUCERS] = {};
    std::int64_t total = 0;
    const std::int64_t target = static_cast<std::int64_t>(PRODUCERS) * PER;
    std::int64_t v;
    while (total < target) {
        if (q.try_pop(v)) {
            int p = static_cast<int>(v >> 56);
            std::int64_t seq = v & 0x00ffffffffffffffLL;
            if (p < 0 || p >= PRODUCERS || seq <= last[p]) fail.store(true);
            last[p] = seq;
            ++count[p];
            ++total;
        } else {
            std::this_thread::yield();
        }
    }
    for (auto& t : ps) t.join();
    MT_CHECK(!fail.load());
    for (int p = 0; p < PRODUCERS; ++p) MT_CHECK_EQ(count[p], PER);
    MT_CHECK_EQ(done.load(), PRODUCERS);
}

}  // namespace

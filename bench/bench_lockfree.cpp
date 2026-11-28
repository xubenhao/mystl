// 无锁队列基准：SPSC/MPSC vs 互斥锁保护的 std::queue（相同工作负载）。
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <queue>
#include <thread>

#include "mystl/concurrent/mpsc_queue.hpp"
#include "mystl/concurrent/spsc_queue.hpp"

namespace {

using clk = std::chrono::steady_clock;
double ms_since(clk::time_point t0) {
    return std::chrono::duration<double, std::milli>(clk::now() - t0).count();
}

template <class F>
double bench_min(F&& f, int rounds = 3) {
    double best = 1e300;
    for (int i = 0; i < rounds; ++i) {
        double t = f();
        if (t < best) best = t;
    }
    return best;
}

constexpr std::int64_t N = 2000000;
// 1P1C：无锁 SPSC
double spsc_lockfree() {
    mystl::spsc_queue<std::int64_t> q(1024);
    auto t0 = clk::now();
    std::thread p([&] {
        for (std::int64_t i = 0; i < N; ++i)
            while (!q.try_push(i)) std::this_thread::yield();
    });
    std::int64_t got = 0, v;
    std::thread c([&] {
        while (got < N)
            if (q.try_pop(v)) ++got;
            else std::this_thread::yield();
    });
    p.join();
    c.join();
    return ms_since(t0);
}

// 1P1C：互斥锁 std::queue
double spsc_mutex() {
    std::queue<std::int64_t> q;
    std::mutex mu;
    auto t0 = clk::now();
    std::thread p([&] {
        for (std::int64_t i = 0; i < N; ++i) {
            std::lock_guard<std::mutex> lk(mu);
            q.push(i);
        }
    });
    std::int64_t got = 0;
    std::thread c([&] {
        while (got < N) {
            bool ok = false;
            {
                std::lock_guard<std::mutex> lk(mu);
                if (!q.empty()) {
                    q.pop();
                    ok = true;
                }
            }
            if (ok) ++got;
            else std::this_thread::yield();
        }
    });
    p.join();
    c.join();
    return ms_since(t0);
}

// 2P1C：无锁 MPSC
double mpsc_lockfree() {
    mystl::mpsc_queue<std::int64_t> q;
    auto t0 = clk::now();
    std::thread p1([&] {
        for (std::int64_t i = 0; i < N / 2; ++i) q.push(i);
    });
    std::thread p2([&] {
        for (std::int64_t i = 0; i < N / 2; ++i) q.push(i);
    });
    std::int64_t got = 0, v;
    std::thread c([&] {
        while (got < N)
            if (q.try_pop(v)) ++got;
            else std::this_thread::yield();
    });
    p1.join();
    p2.join();
    c.join();
    return ms_since(t0);
}

// 2P1C：互斥锁 std::queue
double mpsc_mutex() {
    std::queue<std::int64_t> q;
    std::mutex mu;
    auto t0 = clk::now();
    auto prod = [&] {
        for (std::int64_t i = 0; i < N / 2; ++i) {
            std::lock_guard<std::mutex> lk(mu);
            q.push(i);
        }
    };
    std::thread p1(prod), p2(prod);
    std::int64_t got = 0;
    std::thread c([&] {
        while (got < N) {
            bool ok = false;
            {
                std::lock_guard<std::mutex> lk(mu);
                if (!q.empty()) {
                    q.pop();
                    ok = true;
                }
            }
            if (ok) ++got;
            else std::this_thread::yield();
        }
    });
    p1.join();
    p2.join();
    c.join();
    return ms_since(t0);
}
}  // namespace

int main() {
    std::printf("=========== lock-free queues (2M ops) ===========\n");
    double a = bench_min(spsc_lockfree), b = bench_min(spsc_mutex);
    std::printf("SPSC 1P1C   lockfree %8.2f ms | mutex %8.2f ms | ratio x%.2f\n", a, b, a / b);
    double c = bench_min(mpsc_lockfree), d = bench_min(mpsc_mutex);
    std::printf("MPSC 2P1C   lockfree %8.2f ms | mutex %8.2f ms | ratio x%.2f\n", c, d, c / d);
    std::printf("   (SPSC %.1f | MPSC %.1f | Mops/s)\n", 2000.0 / a, 2000.0 / c);
    std::printf("=================================================\n");
    return 0;
}

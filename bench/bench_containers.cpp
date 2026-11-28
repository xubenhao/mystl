// 容器微基准：mystl 与 std 的横向对比。
#include <mystl/mystl.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <deque>
#include <list>
#include <numeric>
#include <queue>
#include <random>
#include <stack>
#include <vector>

static volatile long long g_sink = 0;
template <class F>
double ms(F&& f) {
    // 多轮测量取最小值：第一轮作为预热（消除缺页/分配器冷启动差异），
    // 取最小值而非均值以排除调度抖动，反映稳态性能。
    double best = 1e30;
    for (int r = 0; r < 3; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        auto t1 = std::chrono::steady_clock::now();
        double m = std::chrono::duration<double, std::milli>(t1 - t0).count();
        if (m < best) best = m;
    }
    return best;
}

void report(const char* name, double mine, double std_time) {
    std::printf("%-40s mystl %9.2f ms | std %9.2f ms | ratio x%.2f\n", name, mine, std_time, mine / std_time);
}

int main() {
    constexpr int N = 5'000'000;
    std::mt19937 rng(1234);
    std::printf("================= mystl vs std =================\n");
    // vector: 自然增长 push_back
    {
        double ta = ms([&] {
            mystl::vector<int> v;
            for (int i = 0; i < N; ++i) v.push_back(i);
            g_sink += v[0];
        });
        double tb = ms([&] {
            std::vector<int> v;
            for (int i = 0; i < N; ++i) v.push_back(i);
            g_sink += v[0];
        });
        report("vector push_back 5M (grow)", ta, tb);
    }

    // vector: reserve 后 push_back
    {
        double ta = ms([&] {
            mystl::vector<int> v;
            v.reserve(N);
            for (int i = 0; i < N; ++i) v.push_back(i);
            g_sink += v[0];
        });
        double tb = ms([&] {
            std::vector<int> v;
            v.reserve(N);
            for (int i = 0; i < N; ++i) v.push_back(i);
            g_sink += v[0];
        });
        report("vector push_back 5M (reserved)", ta, tb);
    }

    // vector: 随机访问求和
    {
        std::vector<int> idx(1'000'000);
        for (auto& x : idx) x = static_cast<int>(rng() % N);
        mystl::vector<int> a(N, 1);
        std::vector<int> b(N, 1);
        double ta = ms([&] {
            long long s = 0;
            for (int i : idx) s += a[i];
            g_sink += s;
        });
        double tb = ms([&] {
            long long s = 0;
            for (int i : idx) s += b[i];
            g_sink += s;
        });
        report("vector random access 1M", ta, tb);
    }

    // deque: 双端 push + 顺序遍历
    {
        constexpr int M = 2'000'000;
        double ta = ms([&] {
            mystl::deque<int> d;
            for (int i = 0; i < M; ++i) { d.push_back(i); d.push_front(i); }
            long long s = 0;
            for (int x : d) s += x;
            g_sink += s;
        });
        double tb = ms([&] {
            std::deque<int> d;
            for (int i = 0; i < M; ++i) { d.push_back(i); d.push_front(i); }
            long long s = 0;
            for (int x : d) s += x;
            g_sink += s;
        });
        report("deque push both ends 2M x2 + scan", ta, tb);
    }

    // list: push_back + 归并排序
    {
        std::vector<int> data(1'000'000);
        for (auto& x : data) x = static_cast<int>(rng());
        double ta = ms([&] {
            mystl::list<int> l(data.begin(), data.end());
            l.sort();
            g_sink += l.front();
        });
        double tb = ms([&] {
            std::list<int> l(data.begin(), data.end());
            l.sort();
            g_sink += l.front();
        });
        report("list push_back 1M + sort", ta, tb);
    }

    // priority_queue: push + pop 全流程
    {
        std::vector<int> data(1'000'000);
        for (auto& x : data) x = static_cast<int>(rng());
        double ta = ms([&] {
            mystl::priority_queue<int> pq;
            for (int x : data) pq.push(x);
            long long s = 0;
            while (!pq.empty()) { s += pq.top(); pq.pop(); }
            g_sink += s;
        });
        double tb = ms([&] {
            std::priority_queue<int> pq;
            for (int x : data) pq.push(x);
            long long s = 0;
            while (!pq.empty()) { s += pq.top(); pq.pop(); }
            g_sink += s;
        });
        report("priority_queue push/pop 1M", ta, tb);
    }

    // queue / stack: 入出队吞吐
    {
        constexpr int M = 3'000'000;
        double ta = ms([&] {
            mystl::queue<int> q;
            for (int i = 0; i < M; ++i) q.push(i);
            long long s = 0;
            while (!q.empty()) { s += q.front(); q.pop(); }
            g_sink += s;
        });
        double tb = ms([&] {
            std::queue<int> q;
            for (int i = 0; i < M; ++i) q.push(i);
            long long s = 0;
            while (!q.empty()) { s += q.front(); q.pop(); }
            g_sink += s;
        });
        report("queue push/pop 3M", ta, tb);
    }

    std::printf("================================================\n");
    return 0;
}

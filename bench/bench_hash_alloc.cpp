// 基准：哈希容器 vs std，固定尺寸分配器 vs 默认分配器。

#include <mystl/containers/hashmap.hpp>
#include <mystl/containers/list.hpp>
#include <mystl/memory/fixed_size_allocator.hpp>
#include <chrono>
#include <cstdio>
#include <list>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

static volatile long long g_sink = 0;
template <class F>
double ms(F&& f) {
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

void report(const char* name, double a, double b) {
    std::printf("%-44s %9.2f ms | %9.2f ms | ratio x%.2f\n", name, a, b, a / b);
}

struct Node {
    long a, b, c, d;
};

int main() {
    constexpr int N = 1'000'000;
    std::mt19937 rng(7);
    std::vector<int> keys(N);
    for (auto& k : keys) k = static_cast<int>(rng());
    std::printf("============== hash: mystl vs std ==============\n");
    // hashmap<int,int> 插入 + 查找 + 删除
    {
        double ta = ms([&] {
            mystl::hashmap<int, int> m;
            for (int k : keys) m.emplace(k, k);
            long long s = 0;
            for (int i = 0; i < N; i += 7) {
                auto it = m.find(i);
                s += it != m.end() ? it->second : 0;
            }
            for (int k : keys) m.erase(k);
            g_sink += s + (long long)m.size();
        });
        double tb = ms([&] {
            std::unordered_map<int, int> m;
            for (int k : keys) m.emplace(k, k);
            long long s = 0;
            for (int i = 0; i < N; i += 7) {
                auto it = m.find(i);
                s += it != m.end() ? it->second : 0;
            }
            for (int k : keys) m.erase(k);
            g_sink += s + (long long)m.size();
        });
        report("hashmap<int,int> insert/find/erase 1M", ta, tb);
    }

    // hashmap<string,int> 插入 + 查找
    {
        std::vector<std::string> skeys;
        skeys.reserve(N / 2);
        for (int i = 0; i < N / 2; ++i) skeys.push_back("k" + std::to_string(rng()));
        double ta = ms([&] {
            mystl::hashmap<std::string, int> m;
            for (auto& k : skeys) ++m[k];
            long long s = 0;
            for (auto& k : skeys) s += m[k];
            g_sink += s;
        });
        double tb = ms([&] {
            std::unordered_map<std::string, int> m;
            for (auto& k : skeys) ++m[k];
            long long s = 0;
            for (auto& k : skeys) s += m[k];
            g_sink += s;
        });
        report("hashmap<string,int> insert/find 500K", ta, tb);
    }

    std::printf("=========== fixed pool vs default =============\n");
    // 原始 churn：512 槽位随机分配/释放 500 万次
    {
        constexpr int SLOTS = 512;
        constexpr int OPS = 5'000'000;
        double ta = ms([&] {
            mystl::fixed_size_allocator<Node> alloc;
            Node* slots[SLOTS] = {};
            std::mt19937 r(99);
            for (int i = 0; i < OPS; ++i) {
                size_t idx = r() % SLOTS;
                if (slots[idx]) { alloc.deallocate(slots[idx], 1); slots[idx] = nullptr; }
                else slots[idx] = alloc.allocate(1);
            }
            for (auto& p : slots) if (p) alloc.deallocate(p, 1);
        });
        double tb = ms([&] {
            Node* slots[SLOTS] = {};
            std::mt19937 r(99);
            for (int i = 0; i < OPS; ++i) {
                size_t idx = r() % SLOTS;
                if (slots[idx]) { ::operator delete(slots[idx]); slots[idx] = nullptr; }
                else slots[idx] = static_cast<Node*>(::operator new(sizeof(Node)));
            }
            for (auto& p : slots) if (p) ::operator delete(p);
        });
        report("raw churn 5M (pool vs operator new)", ta, tb);
    }

    // list 节点分配：mystl::list + 固定池 vs mystl::list + 默认 vs std::list
    {
        constexpr int M = 500'000;
        double ta = ms([&] {
            mystl::list<int, mystl::fixed_size_allocator<int>> l;
            for (int i = 0; i < M; ++i) l.push_back(i);
            while (!l.empty()) l.pop_front();
        });
        double tb = ms([&] {
            mystl::list<int> l;
            for (int i = 0; i < M; ++i) l.push_back(i);
            while (!l.empty()) l.pop_front();
        });
        double tc = ms([&] {
            std::list<int> l;
            for (int i = 0; i < M; ++i) l.push_back(i);
            while (!l.empty()) l.pop_front();
        });
        report("list push/pop 500K (pool | mystl-dft)", ta, tb);
        std::printf("%-44s %9.2f ms (std::list 参考)\n", "list push/pop 500K std", tc);
    }

    // hashmap + 固定池
    {
        double ta = ms([&] {
            mystl::hashmap<int, int, mystl::hash<int>, mystl::equal_to<int>, 
                mystl::fixed_size_allocator<mystl::pair<const int, int>>> m;
            for (int k : keys) m.emplace(k, k);
            for (int k : keys) m.erase(k);
            g_sink += m.size();
        });
        double tb = ms([&] {
            mystl::hashmap<int, int> m;
            for (int k : keys) m.emplace(k, k);
            for (int k : keys) m.erase(k);
            g_sink += m.size();
        });
        report("hashmap insert/erase 1M (pool | dft)", ta, tb);
    }

    std::printf("================================================\n");
    return 0;
}

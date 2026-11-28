// 固定尺寸分配器测试：free-list 复用、预分配、容器注入、n>1 回退、
// 超对齐（alignas(64)）支持、主动收缩 shrink()。

#include <mystl/containers/hashmap.hpp>
#include <mystl/containers/list.hpp>
#include <mystl/containers/vector.hpp>
#include <mystl/memory/fixed_size_allocator.hpp>

#include <cstdint>
#include <string>

#include "mini_test.hpp"

namespace {
struct Payload {
    long a, b, c;
    std::string tag;
};

struct alignas(64) CacheLineOrder {
    long a, b;
};
}  // namespace

MT_TEST(fixed_pool_basic_reuse) {
    // 固定尺寸分配器限制同一线程分配和释放
    mystl::fixed_size_allocator<Payload> alloc;
    // 分配原始内存
    Payload* p1 = alloc.allocate(1);
    // 分配区域构造
    alloc.construct(p1, Payload{1, 2, 3, "x"});
    MT_CHECK_EQ(p1->c, 3);
    MT_CHECK_EQ(alloc.live_slots(), 1u);
    // 析构
    alloc.destroy(p1);
    alloc.deallocate(p1, 1);
    MT_CHECK_EQ(alloc.live_slots(), 0u);

    // LIFO 复用：释放的 slot 应被立即重用（同地址）
    Payload* p2 = alloc.allocate(1);
    MT_CHECK(p2 == p1);
    alloc.deallocate(p2, 1);
}

MT_TEST(fixed_pool_preallocate) {
    // 预分配 4 个块：容量内分配不再新增块
    // 支持预分配块
    mystl::fixed_size_allocator<Payload> alloc(4);
    MT_CHECK_EQ(alloc.blocks(), 4u);
    constexpr size_t cap = 4 * mystl::fixed_size_allocator<Payload>::slots_per_block();
    Payload* ptrs[cap > 2048 ? 2048 : cap];
    constexpr size_t n = cap > 2048 ? 2048 : cap;
    for (size_t i = 0; i < n; ++i) ptrs[i] = alloc.allocate(1);
    MT_CHECK_EQ(alloc.blocks(), 4u);  // 预分配覆盖，零增长
    for (size_t i = 0; i < n; ++i) alloc.deallocate(ptrs[i], 1);
    MT_CHECK_EQ(alloc.live_slots(), 0u);
}

// 支持多个分配器(同类型)共享单个池
MT_TEST(fixed_pool_grow_and_share) {
    mystl::fixed_size_allocator<Payload> a;
    {
        mystl::fixed_size_allocator<Payload> b = a;  // 拷贝共享同一个池
        MT_CHECK(a == b);
        Payload* p = b.allocate(1);
        MT_CHECK_EQ(a.live_slots(), 1u);
        b.deallocate(p, 1);
    }
    MT_CHECK_EQ(a.live_slots(), 0u);

    // 强制多块增长
    constexpr size_t n = mystl::fixed_size_allocator<Payload>::slots_per_block() * 3;
    Payload** ptrs = new Payload*[n];
    for (size_t i = 0; i < n; ++i) ptrs[i] = a.allocate(1);
    MT_CHECK(a.blocks() >= 3);
    for (size_t i = 0; i < n; ++i) a.deallocate(ptrs[i], 1);
    MT_CHECK_EQ(a.live_slots(), 0u);
    delete[] ptrs;
}

MT_TEST(fixed_pool_with_list) {
    // 注入 list：节点经由 rebind 后的池分配
    using Alloc = mystl::fixed_size_allocator<int>;
    Alloc alloc;
    {
        mystl::list<int, Alloc> l(alloc);
        for (int i = 0; i < 10000; ++i) l.push_back(i);
        l.sort();
        int prev = -1;
        for (int x : l) {
            MT_CHECK(x > prev);
            prev = x;
        }
        MT_CHECK_EQ(l.size(), 10000u);
        l.clear();
        MT_CHECK(l.empty());
    }
}

MT_TEST(fixed_pool_with_hashmap) {
    // 注入 hashmap：节点经 rebind 到 fixed_size_allocator<node>
    using Alloc = mystl::fixed_size_allocator<mystl::pair<const int, std::string>>;
    mystl::hashmap<int, std::string, mystl::hash<int>, mystl::equal_to<int>, Alloc> m;
    for (int i = 0; i < 5000; ++i) m.emplace(i, "v" + std::to_string(i));
    MT_CHECK_EQ(m.size(), 5000u);
    for (int i = 0; i < 5000; ++i) MT_CHECK_EQ(m[i], "v" + std::to_string(i));
    for (int i = 0; i < 5000; i += 2) m.erase(i);
    MT_CHECK_EQ(m.size(), 2500u);
}

MT_TEST(fixed_pool_array_fallback) {
    // n > 1 的分配回退全局堆：vector 可以正常使用
    mystl::vector<int, mystl::fixed_size_allocator<int>> v;
    for (int i = 0; i < 1000; ++i) v.push_back(i);
    MT_CHECK_EQ(v.size(), 1000u);
    for (int i = 0; i < 1000; ++i) MT_CHECK_EQ(v[i], i);
}

MT_TEST(fixed_pool_churn_latency_shape) {
    // 分配-释放抖动：验证任意交错序列下 live 计数与内容正确
    mystl::fixed_size_allocator<long> alloc;
    long* slots[512] = {};
    unsigned int seed = 12345;
    for (int step = 0; step < 200000; ++step) {
        seed = seed * 1103515245u + step;
        size_t idx = (seed >> 16) % 512;
        if (slots[idx]) {
            MT_CHECK_EQ(*slots[idx], (long)idx);
            alloc.deallocate(slots[idx], 1);
            slots[idx] = nullptr;
        } else {
            slots[idx] = alloc.allocate(1);
            alloc.construct(slots[idx], (long)idx);
        }
    }
    size_t live = 0;
    for (auto* p : slots)
        if (p) {
            ++live;
            alloc.destroy(p);
            alloc.deallocate(p, 1);
        }
    MT_CHECK_EQ(alloc.live_slots(), 0u);
    (void)live;
}

MT_TEST(fixed_pool_over_aligned) {
    // alignas(64)：slot 起始地址必须 64 对齐（对齐 new 路径）
    using Alloc = mystl::fixed_size_allocator<CacheLineOrder>;
    static_assert(Alloc::slots_per_block() == 64, "slot 按 64 取整后每块 64 个");
    Alloc alloc;
    CacheLineOrder* p = alloc.allocate(1);
    MT_CHECK(reinterpret_cast<std::uintptr_t>(p) % 64 == 0);
    alloc.construct(p, CacheLineOrder{1, 2});
    MT_CHECK_EQ(p->b, 2);
    alloc.destroy(p);
    alloc.deallocate(p, 1);

    // LIFO 复用：同 slot 仍保持 64 对齐
    CacheLineOrder* q = alloc.allocate(1);
    MT_CHECK(q == p);  // 复用同一 slot
    MT_CHECK(reinterpret_cast<std::uintptr_t>(q) % 64 == 0);
    alloc.deallocate(q, 1);
}

MT_TEST(fixed_pool_over_aligned_multi_block) {
    // 多块增长下所有 slot 均满足 64 对齐
    using Alloc = mystl::fixed_size_allocator<CacheLineOrder>;
    constexpr size_t spb = Alloc::slots_per_block();
    Alloc alloc;
    CacheLineOrder* ptrs[spb * 3];
    for (size_t i = 0; i < spb * 3; ++i) {
        ptrs[i] = alloc.allocate(1);
        MT_CHECK(reinterpret_cast<std::uintptr_t>(ptrs[i]) % 64 == 0);
    }
    MT_CHECK(alloc.blocks() >= 3);
    for (size_t i = 0; i < spb * 3; ++i) alloc.deallocate(ptrs[i], 1);
    MT_CHECK_EQ(alloc.live_slots(), 0u);
}

MT_TEST(fixed_pool_over_aligned_array_fallback) {
    // n > 1 回退路径同样满足 alignof(T)（对齐 new/对齐 delete 配对）
    mystl::fixed_size_allocator<CacheLineOrder> alloc;
    CacheLineOrder* arr = alloc.allocate(4);
    MT_CHECK(reinterpret_cast<std::uintptr_t>(arr) % 64 == 0);
    for (int i = 0; i < 4; ++i) alloc.construct(arr + i, CacheLineOrder{i, i * 2});
    for (int i = 0; i < 4; ++i) {
        MT_CHECK_EQ(arr[i].b, i * 2);
        alloc.destroy(arr + i);
    }
    alloc.deallocate(arr, 4);
}

MT_TEST(fixed_pool_shrink) {
    using Alloc = mystl::fixed_size_allocator<Payload>;
    constexpr size_t spb = Alloc::slots_per_block();
    Alloc alloc;
    // 制造峰值：4 块全部占用。前 spb 次分配落在块 0，接下来落在块 1……
    const size_t peak = 4 * spb;
    Payload** ptrs = new Payload*[peak];
    for (size_t i = 0; i < peak; ++i) ptrs[i] = alloc.allocate(1);
    MT_CHECK_EQ(alloc.blocks(), 4u);
    MT_CHECK_EQ(alloc.live_slots(), peak);

    // 只保留块 0 全部 + 块 1 首 slot，释放其余：块 2、3 完全空闲，块 1 部分占用
    for (size_t i = spb + 1; i < peak; ++i) alloc.deallocate(ptrs[i], 1);
    MT_CHECK_EQ(alloc.live_slots(), spb + 1);
    MT_CHECK_EQ(alloc.shrink(), 2u);
    MT_CHECK_EQ(alloc.blocks(), 2u);

    // 收缩后池照常工作：存活 slot 内容未被破坏，新分配正常
    for (size_t i = 0; i < spb; ++i) MT_CHECK(ptrs[i] != nullptr);
    Payload* p = alloc.allocate(1);
    MT_CHECK(p != nullptr);
    MT_CHECK_EQ(alloc.live_slots(), spb + 2);
    alloc.deallocate(p, 1);

    // 释放块 1 的最后一个存活 slot -> 块 1 完全空闲，可整块回收
    alloc.deallocate(ptrs[spb], 1);
    MT_CHECK_EQ(alloc.shrink(), 1u);
    MT_CHECK_EQ(alloc.blocks(), 1u);

    // 全部释放 -> 块 0 也可回收，池归零
    for (size_t i = 0; i < spb; ++i) alloc.deallocate(ptrs[i], 1);
    MT_CHECK_EQ(alloc.live_slots(), 0u);
    MT_CHECK_EQ(alloc.shrink(), 1u);
    MT_CHECK_EQ(alloc.blocks(), 0u);

    // 空池收缩是 no-op；之后分配按需重新建块
    MT_CHECK_EQ(alloc.shrink(), 0u);
    Payload* p2 = alloc.allocate(1);
    MT_CHECK(p2 != nullptr);
    MT_CHECK_EQ(alloc.blocks(), 1u);
    alloc.deallocate(p2, 1);
    delete[] ptrs;
}

MT_TEST(fixed_pool_shrink_noop_when_insufficient_free) {
    // 空闲量不足一整块时收缩必须是 no-op
    using Alloc = mystl::fixed_size_allocator<Payload>;
    constexpr size_t spb = Alloc::slots_per_block();
    Alloc alloc;
    Payload* ptrs[spb];  // 恰好占满一块，free_list 为空
    for (size_t i = 0; i < spb; ++i) ptrs[i] = alloc.allocate(1);
    MT_CHECK_EQ(alloc.blocks(), 1u);
    MT_CHECK_EQ(alloc.shrink(), 0u);
    MT_CHECK_EQ(alloc.blocks(), 1u);
    // 释放一个 slot：空闲量 1 < 每块 slot 数，仍空不出整块
    alloc.deallocate(ptrs[0], 1);
    MT_CHECK_EQ(alloc.shrink(), 0u);
    MT_CHECK_EQ(alloc.blocks(), 1u);
    MT_CHECK_EQ(alloc.live_slots(), spb - 1);
    for (size_t i = 1; i < spb; ++i) alloc.deallocate(ptrs[i], 1);
    MT_CHECK_EQ(alloc.shrink(), 1u);
    MT_CHECK_EQ(alloc.blocks(), 0u);
}

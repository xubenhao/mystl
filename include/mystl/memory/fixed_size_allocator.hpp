// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// fixed_size_allocator：固定尺寸对象的低延迟内存池分配器。
// 低延迟手段（均为手段而非目标）：
// - free-list 复用：allocate/deallocate 热路径为一次指针弹出/压入，严格 O(1)，
//   无系统调用、无锁（线程亲和设计：一个线程一个池）；
// - 空闲 slot 内嵌 next 指针：零额外元数据；
// - 大块预切（block）：一次 operator new 切出数百个 slot，摊薄分配成本，同块 slot 地址连续，缓存友好；
// - 启动期预分配：构造函数可预建若干 block，热线程不再触碰堆；
// - LIFO 复用：刚释放的 slot 最热（大概率仍在 cache 中）。
//
// 对齐：alignof 驱动。用户声明 alignas(64) 的类型自然获得 64 对齐
// （高频交易场景缓存行对齐对象的常规需求）；块分配按对齐需求走
// C++17 对齐 new/delete 并严格配对。上限 128 为防滥用护栏。
//
// 收缩：池只增不减，另提供显式 shrink()（非热路径）释放所有完全空闲的块，
// 供峰值过后（如收盘后）做 RSS 回落。调用须与池属线程串行，
// 期间不得有并发 allocate/deallocate；不得出现在分配热路径上。
//
// 延迟特性优于通用分配器的原因：通用分配器要处理任意尺寸（size-class 查找、
// 线程缓存与中心池交互、合并切割），而本分配器只有一个尺寸，路径上没有任何分支。
//
// 使用方式：作为 STL 风格分配器注入容器，如
//   mystl::list<Order, mystl::fixed_size_allocator<list_node_like>>
// 注意 rebind 语义：容器内部 rebind 到节点类型后，节点类型拥有自己的池。
// n > 1 的 allocate（如 vector 的连续存储）回退到 ::operator new。
//
// 线程模型：单线程亲和（refcount 非原子）。多线程场景请每线程各持一个池。

#include <cstddef>
#include <new>
#include "../core/allocator.hpp"  // 提供 allocator_traits 协同
#include "../core/utility.hpp"

// GCC -Wuse-after-free 误报抑制：编译器内联后无法跟踪池的 refcount，
// 会把"析构路径上可能 delete 池"误判为观测接口的读取必悬垂。
// 正确用法下共享拷贝持有引用，池不会提前释放。
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wuse-after-free"
#endif

// 简单说就是分配块，切分块成多个独立元素，加入空闲链表
namespace mystl {
namespace detail {
template <class T>
struct fixed_pool {
    struct free_node {
        free_node* next;
    };

    // 对齐：alignof 驱动（与 alignof(void*) 取大，保证空闲链 next 指针可内嵌）。
    // 对齐要求，既满足类型T，也满足指针。
    static constexpr std::size_t alignment = alignof(T) > alignof(void*) ? alignof(T) : alignof(void*);
    // 保证单个槽尺寸可以容纳T和free_node
    static constexpr std::size_t slot_raw = sizeof(T) > sizeof(free_node) ? sizeof(T) : sizeof(free_node);
    // slot 尺寸向上对齐到 alignment，保证每个 slot 起始地址对齐。
    // slot_size是alignment倍数+足够容纳slot_raw
    static constexpr std::size_t slot_size = (slot_raw + alignment - 1) / alignment * alignment;
    // 块头保存前一个块的指针（侵入式块链）。
    // header_size是alignment倍数+足够容纳void*
    static constexpr std::size_t header_size = (sizeof(void*) + alignment - 1) / alignment * alignment;
    // 每块 slot 数：目标块约 4KB，限制在 [16, 1024]。
    // 控制每个块内元素数量
    static constexpr std::size_t block_slots =
        sizeof(T) >= 4096 ? 8 : (4096 / sizeof(T) < 16 ? 16 : (4096 / sizeof(T) > 1024 ? 1024 : 4096 / sizeof(T)));
    // 块总尺寸（含头）与 slot 区尺寸：编译期常量，shrink 据此做地址区间判定。
    static constexpr std::size_t block_bytes = header_size + slot_size * block_slots;
    static constexpr std::size_t slots_bytes = slot_size * block_slots;

    // 上限 128 为防滥用护栏：页面级以上的对齐不属于本池的用途；
    // alignof(T) <= 128 的类型（含高频交易常见的 alignas(64)）均受支持。
    static_assert(alignment <= 128, "fixed_size_allocator: alignment above 128 is almost certainly a misuse");

    // 内存分配/释放（块与 n>1 回退路径共用）。alignment 超过默认 new 对齐
    // （__STDCPP_DEFAULT_NEW_ALIGNMENT__，x86-64 上为 16）时必须走 C++17
    // 对齐 new，且 delete 以同一 align_val_t 严格配对——混用是未定义行为。
    // 注意 alignment > 16 仅当 alignof(T) > 16 时发生，此时 alignment == alignof(T)，
    // 故同一对函数既满足池 slot 的对齐，也满足 n>1 回退路径的契约对齐 alignof(T)。
    static void* alloc_bytes(std::size_t bytes) {
        // 保证分配的地址首地址满足对齐要求
        if constexpr (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
            return ::operator new(bytes, std::align_val_t(alignment));
        } else {
            return ::operator new(bytes);
        }
    }
    static void free_bytes(void* p) noexcept {
        // 搭配
        if constexpr (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
            ::operator delete(p, std::align_val_t(alignment));
        } else {
            ::operator delete(p);
        }
    }

    free_node* free_list = nullptr;
    void* blocks = nullptr;    // 侵入式块链表头
    std::size_t refcount = 1;  // 非原子：线程亲和
    std::size_t live = 0;      // 存活 slot 数（统计/泄漏检查）
    std::size_t block_count = 0;
    // 建块并把全部 slot 挂入 free_list：预分配的块因此立即可用。
    void add_block() {
        // 分配块（对齐需求由 alloc_bytes 保证：块基址对齐 -> 头后首个 slot 对齐）
        char* blk = static_cast<char*>(alloc_bytes(block_bytes));
        // 对块以头插发构建链表
        *reinterpret_cast<void**>(blk) = blocks;
        blocks = blk;
        ++block_count;
        char* slot = blk + header_size;
        for (std::size_t i = 0; i < block_slots; ++i, slot += slot_size) {
            auto* f = reinterpret_cast<free_node*>(slot);
            // 把块中每个元素以头插法放入空闲元素链表
            f->next = free_list;
            free_list = f;
        }
    }

    // 预先分配若干块
    void preallocate(std::size_t nblocks) {
        for (std::size_t i = 0; i < nblocks; ++i) add_block();
    }

    void release() {
        while (blocks) {
            void* nx = *reinterpret_cast<void**>(blocks);
            // 释放此块
            free_bytes(blocks);
            // 新的首块
            blocks = nx;
        }
    }

    // ------------------------------------------------------------ 主动收缩
    // 释放所有"完全空闲"的块（块内全部 slot 均在 free_list 上），返回释放的
    // 块数；含有存活 slot 的块一律保留，收缩后容量始终 >= live。
    //
    // 代价 O((blocks + 空闲slot)·log blocks)。纯离线操作：只在属线程静止期
    // 调用（典型时机：收盘后/低峰期），调用期间不得有并发的
    // allocate/deallocate（线程亲和设计下由调用方保证）。
    // 不得出现在分配热路径上——判定"块是否全空"需要块归属信息，
    // 而该信息若挂在 deallocate 上（per-block 计数/每 slot 块指针）
    // 会直接破坏本分配器"热路径零元数据"的定位，故只在收缩时重建。
    // scratch 走全局堆单次分配，可能抛 std::bad_alloc（此时池原样不变）。
    std::size_t shrink() {
        const std::size_t bcount = block_count;
        if (bcount == 0) return 0;
        if (bcount * block_slots - live < block_slots) return 0;  // 连一整块都空不出来

        // 单次分配两份 scratch：排序后的块基址 + 每块空闲计数。
        constexpr std::size_t elem = sizeof(char*) > sizeof(std::size_t) ? sizeof(char*) : sizeof(std::size_t);
        char* scratch = static_cast<char*>(::operator new(bcount * elem * 2));
        char** bases = reinterpret_cast<char**>(scratch);
        std::size_t* counts = reinterpret_cast<std::size_t*>(scratch + bcount * elem);

        // 第 1 遍：收集全部块基址并排序（供第 2/3/4 遍二分定位 slot 所属块）。
        std::size_t nb = 0;
        for (void* b = blocks; b; b = *reinterpret_cast<void**>(b))
            bases[nb++] = static_cast<char*>(b);
        sort_bases(bases, nb);

        // 第 2 遍：统计每块空闲 slot 数。free_list 此阶段保持只读。
        for (std::size_t i = 0; i < nb; ++i) counts[i] = 0;
        for (free_node* f = free_list; f; f = f->next)
            ++counts[find_block(bases, nb, reinterpret_cast<char*>(f))];

        // 判定可释放块：整块全空。用 size_t(-1) 在 counts 里打"待释放"标记。
        for (std::size_t i = 0; i < nb; ++i)
            if (counts[i] == block_slots) counts[i] = static_cast<std::size_t>(-1);

        // 第 3 遍：重建 free_list，剔除待释放块中的 slot。顺序会反转
        // （LIFO 近似保留；free_list 顺序本就不是接口契约）。
        // 必须先完成本遍再释放任何块——待释放块中的 free_node 此刻仍挂在
        // 旧 free_list 上，先释放块再遍历就会读到已归还的内存。
        free_node* new_list = nullptr;
        for (free_node* f = free_list; f;) {
            free_node* nx = f->next;
            std::size_t bi = find_block(bases, nb, reinterpret_cast<char*>(f));
            // 把未释放空闲元素转移到new_list
            if (counts[bi] != static_cast<std::size_t>(-1)) {
                f->next = new_list;
                new_list = f;
            }
            f = nx;
        }
        // 完成空闲链表的更新
        free_list = new_list;

        // 第 4 遍：从侵入式块链摘除并释放待释放块。
        std::size_t freed = 0;
        void** pp = &blocks;
        while (*pp) {
            char* b = static_cast<char*>(*pp);
            // 对于需要释放的块
            if (counts[find_block(bases, nb, b)] == static_cast<std::size_t>(-1)) {
                // 从链表移除
                *pp = *reinterpret_cast<void**>(b);
                // 释放
                free_bytes(b);
                ++freed;
            } else {
                pp = reinterpret_cast<void**>(b);
            }
        }
        block_count -= freed;
        // 临时性辅助移除
        ::operator delete(scratch);
        return freed;
    }

private:
    // shrink 专用静态工具：块是统一尺寸的连续地址区间
    // [base + header_size, base + header_size + slots_bytes)，
    // 二分定位 p 所属块。前置条件：p 确属某块（调用方保证）。
    static std::size_t find_block(char* const* bases, std::size_t n, char* p) {
        std::size_t lo = 0, hi = n;  // 不变式：bases[lo] <= p
        while (lo + 1 < hi) {
            std::size_t mid = lo + (hi - lo) / 2;
            if (bases[mid] <= p) lo = mid;
            else hi = mid;
        }
        return lo;
    }

    // 块基址排序：归并排序。O(n log n) 最坏担保；每次对半切分，
    // 递归深度恒为 ⌈log2 n⌉（百万级块数约 20 层），不受地址分布影响，
    // 无快排式退化与栈溢出之忧。tmp 为一次性辅助数组（内部申请）。
    static void sort_bases(char** a, std::size_t n) {
        if (n < 2) return;
        char** tmp = static_cast<char**>(::operator new(n * sizeof(char*)));
        merge_sort(a, tmp, n);
        ::operator delete(tmp);
    }

    // [0, n) 归并排序：前半、后半分别排好序后归并。
    static void merge_sort(char** a, char** tmp, std::size_t n) {
        if (n < 2) return;   // 没有它，n=0/1 时无限递归
        const std::size_t half = n / 2;
        merge_sort(a, tmp, half);                    // 前半有序
        merge_sort(a + half, tmp + half, n - half);  // 后半有序
        std::size_t i = 0, j = half, k = 0;
        while (i < half && j < n) tmp[k++] = a[i] <= a[j] ? a[i++] : a[j++];
        while (i < half) tmp[k++] = a[i++];
        while (j < n) tmp[k++] = a[j++];
        for (k = 0; k < n; ++k) a[k] = tmp[k];  // 有序结果拷回原区间
    }
};

}  // namespace detail

template <class T>
class fixed_size_allocator {
    using pool_t = detail::fixed_pool<T>;

public:
    using value_type = T;
    using pointer = T*;
    using size_type = std::size_t;

    // 取得用以分配另一种类型的分配器
    template <class U>
    struct rebind { using other = fixed_size_allocator<U>; };

    fixed_size_allocator() : pool_(new pool_t()) {}
    // 预分配 prealloc_blocks 个块（启动期预热，热线程零堆操作）。
    explicit fixed_size_allocator(std::size_t prealloc_blocks) : pool_(new pool_t()) {
        pool_->preallocate(prealloc_blocks);
    }

    fixed_size_allocator(const fixed_size_allocator& o) noexcept : pool_(o.pool_) {
        ++pool_->refcount;
    }

    // rebind 构造：不同类型各自独立成池。
    template <class U>
    fixed_size_allocator(const fixed_size_allocator<U>&) : pool_(new pool_t()) {}

    fixed_size_allocator& operator=(const fixed_size_allocator& o) noexcept {
        if (this != &o) {
            release_ref();
            pool_ = o.pool_;
            ++pool_->refcount;
        }
        return *this;
    }

    ~fixed_size_allocator() { release_ref(); }

    // 分配n个元素空间
    T* allocate(std::size_t n) {
        if (n == 1) {  // 热路径：free-list 弹出，严格 O(1)
            ++pool_->live;
            // 无空闲，添加新块
            if (!pool_->free_list) pool_->add_block();
            // 空闲链表
            typename pool_t::free_node* f = pool_->free_list;
            pool_->free_list = f->next;
            // 可容纳T的原始内存
            return reinterpret_cast<T*>(f);
        }
        // 连续数组请求回退全局堆（兼容 vector 等）；对齐契约与池 slot 一致
        // （over-aligned T 走对齐 new，见 pool::alloc_bytes）。
        return static_cast<T*>(pool_t::alloc_bytes(n * sizeof(T)));
    }

    void deallocate(T* p, std::size_t n) noexcept {
        if (n == 1) {  // 热路径：free-list 压入（LIFO，缓存最热）
            auto* f = reinterpret_cast<typename pool_t::free_node*>(p);
            // 头插法释放
            f->next = pool_->free_list;
            pool_->free_list = f;
            --pool_->live;
        } else {
            pool_t::free_bytes(p);
        }
    }

    // 对地址处执行U类型构造
    template <class U, class... Args>
    void construct(U* p, Args&&... args) {
        ::new (static_cast<void*>(p)) U(mystl::forward<Args>(args)...);
    }

    // 析构
    template <class U>
    void destroy(U* p) { p->~U(); }
    // 最大支持元素数
    size_type max_size() const noexcept { return static_cast<size_type>(-1) / sizeof(T); }
    // 观测接口
    std::size_t live_slots() const noexcept { return pool_->live; }
    std::size_t blocks() const noexcept { return pool_->block_count; }
    static constexpr std::size_t slots_per_block() noexcept { return pool_t::block_slots; }

    // 主动收缩（非热路径）：释放池中所有完全空闲的块，返回释放的块数。
    // 必须与池属线程串行调用（线程亲和），典型时机：收盘后/低峰期；
    // 调用期间不得有并发的 allocate/deallocate。
    std::size_t shrink() { return pool_->shrink(); }
    bool operator==(const fixed_size_allocator& o) const noexcept {
        return pool_ == o.pool_;
    }
    bool operator!=(const fixed_size_allocator& o) const noexcept {
        return pool_ != o.pool_;
    }
private:
    // 只有引用数递减后变为0，再释放
    void release_ref() noexcept {
        if (pool_ && --pool_->refcount == 0) {
            pool_->release();
            delete pool_;
        }
    }

    pool_t* pool_;
};

}  // namespace mystl

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

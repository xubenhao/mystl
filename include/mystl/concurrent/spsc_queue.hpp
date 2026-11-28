// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// spsc_queue：单生产者单消费者有界无锁队列（环形缓冲）。
// 正确性基石：
// - 只有一个生产者写 tail_、只有一个消费者写 head_——各自是私有变量，
//   对方只读，因此不需要任何互斥，只需内存序保证；
// - release/acquire 配对：生产者先构造元素、再 release 发布 tail_；
//   消费者 acquire 读 tail_ 后，元素构造对其可见（消费端对称）；
// - 缓存行隔离：head_/tail_ 各占一条缓存行，消除 false sharing——
//   否则生产者每推一个元素都会使消费者的 head_ 缓存行失效；
// - 影子索引（Vyukov 优化）：各方缓存对方的索引快照，仅在快照显示满/空时才真正读对方的原子变量，把跨核缓存行传输降到批量级。
//
// 容量为 2 的幂，索引为单调递增计数器（不取模），槽位定位用掩码，
// 空/满判定用 tail - head 差值——容量可全部用满，无"浪费一槽"。

#include <atomic>
#include <cstddef>
#include <new>
#include "../core/allocator.hpp"
#include "../core/type_traits.hpp"
#include "../core/utility.hpp"

namespace mystl {
#ifndef MYSTL_CACHE_LINE
#define MYSTL_CACHE_LINE 64
#endif

template <class T, class Alloc = mystl::allocator<T>>
class spsc_queue {
    using alloc_traits = allocator_traits<Alloc>;
public:
    using value_type = T;
    using size_type = std::size_t;
    // capacity 向上取整到 2 的幂，至少 2。
    explicit spsc_queue(size_type capacity, const Alloc& a = Alloc())
        : alloc_(a) {
        size_type cap = 2;
        while (cap < capacity) cap <<= 1;
        capacity_ = cap;
        mask_ = cap - 1;
        buffer_ = alloc_traits::allocate(alloc_, cap);
    }

    ~spsc_queue() {
        // 析构时双方应已停止并发；直接销毁未消费元素（不要求 T 可默认构造）。
        const size_type h = head_.value.load(std::memory_order_relaxed);
        const size_type t = tail_.value.load(std::memory_order_relaxed);
        for (size_type i = h; i != t; ++i)
            alloc_traits::destroy(alloc_, buffer_ + (i & mask_));
        alloc_traits::deallocate(alloc_, buffer_, capacity_);
    }

    spsc_queue(const spsc_queue&) = delete;
    spsc_queue& operator=(const spsc_queue&) = delete;
    size_type capacity() const noexcept { return capacity_; }
    bool empty() const noexcept {
        return head_.value.load(std::memory_order_acquire) == tail_.value.load(std::memory_order_acquire);
    }
    // 近似值：无锁语义下无法取得精确瞬时值。
    size_type size() const noexcept {
        return tail_.value.load(std::memory_order_acquire) - head_.value.load(std::memory_order_acquire);
    }
    // ---- 生产者侧（仅一个线程可调用）----
    template <class... Args>
    bool try_emplace(Args&&... args) {
        const size_type t = tail_.value.load(std::memory_order_relaxed);
        // head_cache未及时更新下，t - head_cache_可能比实际值大
        if (t - head_cache_ >= capacity_) {  // 快照显示满，核实一次
            head_cache_ = head_.value.load(std::memory_order_acquire);
            if (t - head_cache_ >= capacity_) return false;
        }
        alloc_traits::construct(alloc_, buffer_ + (t & mask_), mystl::forward<Args>(args)...);
        tail_.value.store(t + 1, std::memory_order_release);
        return true;
    }
    bool try_push(const T& v) { return try_emplace(v); }
    bool try_push(T&& v) { return try_emplace(mystl::move(v)); }
    // ---- 消费者侧（仅一个线程可调用）----
    bool try_pop(T& out) {
        const size_type h = head_.value.load(std::memory_order_relaxed);
        // tail_cache缓存下，tail_cache可能比实际值小
        if (tail_cache_ == h) {  // 快照显示空，核实一次
            tail_cache_ = tail_.value.load(std::memory_order_acquire);
            if (tail_cache_ == h) return false;
        }
        T* slot = buffer_ + (h & mask_);
        out = mystl::move(*slot);
        alloc_traits::destroy(alloc_, slot);
        head_.value.store(h + 1, std::memory_order_release);
        return true;
    }

private:
    Alloc alloc_;
    T* buffer_ = nullptr;
    size_type capacity_ = 0;
    size_type mask_ = 0;
    // 写侧与读侧各居一条缓存行，杜绝 false sharing。
    struct alignas(MYSTL_CACHE_LINE) index_holder {
        std::atomic<size_type> value{0};
    };
    // 存在元素时指向首元素位置
    index_holder head_;  // 消费者写、生产者读
    // 存在元素时指向尾后位置
    index_holder tail_;  // 生产者写、消费者读
    // 影子索引：各自缓存对方的快照（无需原子，单边私有）。
    size_type head_cache_ = 0;  // 生产者私有
    size_type tail_cache_ = 0;  // 消费者私有
};

}  // namespace mystl

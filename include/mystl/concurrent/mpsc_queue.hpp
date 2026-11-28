// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// mpsc_queue：多生产者单消费者无锁队列（Dmitry Vyukov 链式算法）。
// 正确性基石：
// - 生产者仅用一次 exchange 把节点挂到链尾：prev = head_.exchange(n)；
//   该交换本身即串行化点，多个生产者的次序由 exchange 的全序决定；
//   prev->next.store(release) 把节点"补链"——消费者可能短暂看到一个
//   已交换但尚未补链的中间态，因此 try_pop 遇到 tail 无后继时返回
//   false（调用方稍后重试），这是该算法换取生产者仅一次 RMW 的代价；
// - 消费者独占 tail_：pop 时读取 tail_->next（acquire，与生产者的release 补链配对），取出 next 节点的元素，
//   原tail被回收——原tail->next成为新的tail，桩节点不携带值；
// - 节点内存由可插拔分配器提供（容器惯例）。
//
// 与 spsc_queue 的取舍：MPSC 无法避免生产者的原子 RMW（exchange），
// 且 pop 有"暂时性失败"语义；但生产者数量不受限，且入队永不被"满"拒绝
// （无界，受内存约束）。

#include <atomic>
#include <cstddef>

#include "../core/allocator.hpp"
#include "../core/utility.hpp"
namespace mystl {

#ifndef MYSTL_CACHE_LINE
#define MYSTL_CACHE_LINE 64
#endif

template <class T, class Alloc = mystl::allocator<T>>
class mpsc_queue {
    struct node {
        std::atomic<node*> next{nullptr};
        // 一块 “和 T 一样大、一样对齐、但没有构造 T”的原始字节区。
        typename std::aligned_storage<sizeof(T), alignof(T)>::type storage;
    };
    // 基于Alloc取得用于分配node的分配器
    using node_alloc = typename allocator_traits<Alloc>::template rebind_alloc<node>;
    using node_traits = allocator_traits<node_alloc>;
public:
    using value_type = T;
    using size_type = std::size_t;
    explicit mpsc_queue(const Alloc& a = Alloc()) : alloc_(a) {
        // 哨兵节点
        node* stub = node_traits::allocate(alloc_, 1);
        stub->next.store(nullptr, std::memory_order_relaxed);
        tail_.value = stub;
        head_.value.store(stub, std::memory_order_relaxed);
    }

    ~mpsc_queue() {  // 析构时各方应已停止并发
        // 从哨兵开始
        node* n = tail_.value;
        while (n) {
            node* nx = n->next.load(std::memory_order_relaxed);
            // 哨兵无需析构
            if (n != tail_.value) destroy_value(n);  // 未消费节点
            node_traits::deallocate(alloc_, n, 1);
            n = nx;
        }
    }

    mpsc_queue(const mpsc_queue&) = delete;
    mpsc_queue& operator=(const mpsc_queue&) = delete;
    // ---- 生产者侧（任意多线程并发）----
    template <class... Args>
    void emplace(Args&&... args) {
        node* n = node_traits::allocate(alloc_, 1);
        try {
            node_traits::construct(alloc_, reinterpret_cast<T*>(&n->storage), mystl::forward<Args>(args)...);
        } catch (...) {
            node_traits::deallocate(alloc_, n, 1);
            throw;
        }
        n->next.store(nullptr, std::memory_order_relaxed);
        // head.value指向新插入节点
        // 通过exchange实现多个生产者并发下head_和链式结构正确性（原子交换起到串行化效果）
        node* prev = head_.value.exchange(n, std::memory_order_acq_rel);
        // 建立链式关系（发布时，node已经正确构造和初始化）
        prev->next.store(n, std::memory_order_release);  // 补链，对消费者发布
    }
    void push(const T& v) { emplace(v); }
    void push(T&& v) { emplace(mystl::move(v)); }
    // ---- 消费者侧（仅一个线程可调用）----
    // false 两种含义：队列空，或某生产者正处于 exchange 与补链之间
    // （"暂时性失败"）。调用方应稍后重试。
    bool try_pop(T& out) {
        // 哨兵
        node* t = tail_.value;
        // 首节点
        // t->next存在单个生产者和单个消费者并发访问同个节点的next的情况，release+acquire保证配对，进而保证并发正确性
        node* next = t->next.load(std::memory_order_acquire);
        if (!next) return false;
        // 节点内元素
        T* val = reinterpret_cast<T*>(&next->storage);
        out = mystl::move(*val);
        val->~T();
        // 更新哨兵
        tail_.value = next;          // next 成为新桩节点
        node_traits::deallocate(alloc_, t, 1);  // 回收旧桩
        return true;
    }

    // 近似判定：与 try_pop 一样可能受中间态影响。
    bool empty() const noexcept {
        node* t = tail_.value;
        return t->next.load(std::memory_order_acquire) == nullptr && head_.value.load(std::memory_order_acquire) == t;
    }

private:
    static void destroy_value(node* n) {
        reinterpret_cast<T*>(&n->storage)->~T();
    }

    node_alloc alloc_;
    struct alignas(MYSTL_CACHE_LINE) atomic_head {
        std::atomic<node*> value{nullptr};
    };
    struct alignas(MYSTL_CACHE_LINE) plain_tail {
        node* value = nullptr;
    };
    // 多个生产者并发访问，尾节点位置
    atomic_head head_;  // 生产者交换点
    // 单个消费者访问，哨兵节点位置
    plain_tail tail_;   // 消费者独占
};

}  // namespace mystl

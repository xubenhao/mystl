// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// priority_queue：
// 基于 vector + 堆算法的容器适配器（默认大顶堆）。
#include "../core/algorithm.hpp"
#include "../core/functional.hpp"
#include "vector.hpp"

namespace mystl {

// 优先队列，基于堆算法，一般采用数组作为底层，逻辑上是满二叉树
template <class T, class Container = vector<T>, class Compare = less<typename Container::value_type>>
class priority_queue {
public:
    using container_type = Container;
    using value_compare = Compare;
    using value_type = typename Container::value_type;
    using size_type = typename Container::size_type;
    using reference = typename Container::reference;
    using const_reference = typename Container::const_reference;
    priority_queue() : c_(), comp_() {}
    explicit priority_queue(const Compare& comp) : c_(), comp_(comp) {}
    // 基于传入容器建堆
    priority_queue(const Compare& comp, const Container& c) : c_(c), comp_(comp) {
        mystl::make_heap(c_.begin(), c_.end(), comp_);
    }
    priority_queue(const Compare& comp, Container&& c) : c_(mystl::move(c)), comp_(comp) {
        mystl::make_heap(c_.begin(), c_.end(), comp_);
    }
    template <class InputIt>
    priority_queue(InputIt first, InputIt last, const Compare& comp = Compare())
        : c_(first, last), comp_(comp) {
        mystl::make_heap(c_.begin(), c_.end(), comp_);
    }

    bool empty() const { return c_.empty(); }
    size_type size() const { return c_.size(); }
    const_reference top() const { return c_.front(); }
    void push(const value_type& v) {
        // 元素放入尾部
        c_.push_back(v);
        // 只有尾元素和其父可能不满足一致性约束，向上调节
        mystl::push_heap(c_.begin(), c_.end(), comp_);
    }
    void push(value_type&& v) {
        c_.push_back(mystl::move(v));
        mystl::push_heap(c_.begin(), c_.end(), comp_);
    }
    // 通过在尾后位置构造元素再更新尾后位置实现尾部插入，再调节
    template <class... Args>
    void emplace(Args&&... args) {
        c_.emplace_back(mystl::forward<Args>(args)...);
        mystl::push_heap(c_.begin(), c_.end(), comp_);
    }

    // 首元素转移到尾部，容量减1，再调节
    void pop() {
        mystl::pop_heap(c_.begin(), c_.end(), comp_);
        c_.pop_back();
    }

    void swap(priority_queue& o) noexcept(noexcept(c_.swap(o.c_))) {
        c_.swap(o.c_);
        mystl::swap(comp_, o.comp_);
    }

protected:
    Container c_;
    Compare comp_;
};

template <class T, class Container, class Compare>
void swap(priority_queue<T, Container, Compare>& a, priority_queue<T, Container, Compare>& b) noexcept(noexcept(a.swap(b))) {
    a.swap(b);
}

}  // namespace mystl

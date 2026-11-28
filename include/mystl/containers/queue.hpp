// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// queue：
// 容器适配器，默认底层 deque（list 亦可）。
#include "deque.hpp"

namespace mystl {

template <class T, class Container = deque<T>>
class queue {
public:
    using container_type = Container;
    using value_type = typename Container::value_type;
    using size_type = typename Container::size_type;
    using reference = typename Container::reference;
    using const_reference = typename Container::const_reference;
    queue() : c_() {}
    explicit queue(const Container& c) : c_(c) {}
    explicit queue(Container&& c) : c_(mystl::move(c)) {}

    bool empty() const { return c_.empty(); }
    size_type size() const { return c_.size(); }
    // 首元素访问
    reference front() { return c_.front(); }
    const_reference front() const { return c_.front(); }
    // 尾元素访问
    reference back() { return c_.back(); }
    const_reference back() const { return c_.back(); }

    // 入队列
    void push(const value_type& v) { c_.push_back(v); }
    void push(value_type&& v) { c_.push_back(mystl::move(v)); }
    // 在尾后位置构造并更新尾后位置来实现尾部插入
    template <class... Args>
    decltype(auto) emplace(Args&&... args) { return c_.emplace_back(mystl::forward<Args>(args)...); }
    // 出队
    void pop() { c_.pop_front(); }
    void swap(queue& o) noexcept(noexcept(c_.swap(o.c_))) { c_.swap(o.c_); }

    friend bool operator==(const queue& a, const queue& b) { return a.c_ == b.c_; }
    friend bool operator!=(const queue& a, const queue& b) { return a.c_ != b.c_; }
    friend bool operator<(const queue& a, const queue& b) { return a.c_ < b.c_; }
    friend bool operator>(const queue& b, const queue& a) { return a < b; }
    friend bool operator<=(const queue& a, const queue& b) { return !(b < a); }
    friend bool operator>=(const queue& a, const queue& b) { return !(a < b); }

protected:
    Container c_;
};

template <class T, class Container>
void swap(queue<T, Container>& a, queue<T, Container>& b) noexcept(noexcept(a.swap(b))) {
    a.swap(b);
}

}  // namespace mystl

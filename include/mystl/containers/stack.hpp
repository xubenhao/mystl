// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// stack：
// 容器适配器，默认底层 deque。
#include "deque.hpp"

namespace mystl {

template <class T, class Container = deque<T>>
class stack {
public:
    using container_type = Container;
    using value_type = typename Container::value_type;
    using size_type = typename Container::size_type;
    using reference = typename Container::reference;
    using const_reference = typename Container::const_reference;
    stack() : c_() {}
    explicit stack(const Container& c) : c_(c) {}
    explicit stack(Container&& c) : c_(mystl::move(c)) {}

    bool empty() const { return c_.empty(); }
    size_type size() const { return c_.size(); }
    // 访问栈顶元素--最后放入元素
    reference top() { return c_.back(); }
    const_reference top() const { return c_.back(); }
    // 入栈
    void push(const value_type& v) { c_.push_back(v); }
    void push(value_type&& v) { c_.push_back(mystl::move(v)); }
    // 通过在尾后位置进行构造再更新尾后位置实现尾部插入新元素
    template <class... Args>
    decltype(auto) emplace(Args&&... args) { return c_.emplace_back(mystl::forward<Args>(args)...); }
    // 栈顶元素出桟
    void pop() { c_.pop_back(); }
    void swap(stack& o) noexcept(noexcept(c_.swap(o.c_))) { c_.swap(o.c_); }

    friend bool operator==(const stack& a, const stack& b) { return a.c_ == b.c_; }
    friend bool operator!=(const stack& a, const stack& b) { return a.c_ != b.c_; }
    friend bool operator<(const stack& a, const stack& b) { return a.c_ < b.c_; }
    friend bool operator>(const stack& a, const stack& b) { return b < a; }
    friend bool operator<=(const stack& a, const stack& b) { return !(b < a); }
    friend bool operator>=(const stack& a, const stack& b) { return !(a < b); }

protected:
    Container c_;
};

template <class T, class Container>
void swap(stack<T, Container>& a, stack<T, Container>& b) noexcept(noexcept(a.swap(b))) {
    a.swap(b);
}

}  // namespace mystl

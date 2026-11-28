// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// array：
// 1.容量固定数组
// 2.元素连续存储+随机访问迭代器
#include <cstddef>
#include <stdexcept>

#include "../core/algorithm.hpp"
#include "../core/iterator.hpp"
#include "../core/utility.hpp"
namespace mystl {

template <class T, std::size_t N>
struct array {
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;
    // 反向迭代器基于适配器实现
    using reverse_iterator = mystl::reverse_iterator<iterator>;
    using const_reverse_iterator = mystl::reverse_iterator<const_iterator>;
    // 公开数据成员以保持聚合属性（支持列表初始化）。
    T elems_[N > 0 ? N : 1];
    // 容器内元素全部设置为指定值
    void fill(const T& value) { mystl::fill(begin(), end(), value); }
    // 逐个元素进行交换（交换元素存在移动语义时使用移动语义，否则退化为拷贝语义）
    void swap(array& other) noexcept {
        for (size_type i = 0; i < N; ++i) mystl::swap(elems_[i], other.elems_[i]);
    }

    iterator begin() noexcept { return elems_; }
    const_iterator begin() const noexcept { return elems_; }
    const_iterator cbegin() const noexcept { return elems_; }
    iterator end() noexcept { return elems_ + N; }
    const_iterator end() const noexcept { return elems_ + N; }
    const_iterator cend() const noexcept { return elems_ + N; }

    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }

    constexpr size_type size() const noexcept { return N; }
    constexpr size_type max_size() const noexcept { return N; }
    constexpr bool empty() const noexcept { return N == 0; }
    // 随机访问
    reference operator[](size_type i) { return elems_[i]; }
    const_reference operator[](size_type i) const { return elems_[i]; }
    // at会对索引合法性进行检测
    reference at(size_type i) {
        if (i >= N) throw std::out_of_range("mystl::array::at");
        return elems_[i];
    }
    const_reference at(size_type i) const {
        if (i >= N) throw std::out_of_range("mystl::array::at");
        return elems_[i];
    }
    // 首元素
    reference front() { return elems_[0]; }
    const_reference front() const { return elems_[0]; }
    // 尾元素
    reference back() { return elems_[N > 0 ? N - 1 : 0]; }
    const_reference back() const { return elems_[N > 0 ? N - 1 : 0]; }
    // 数据区域起始地址
    pointer data() noexcept { return elems_; }
    const_pointer data() const noexcept { return elems_; }
};

// 逐个元素对比，均一致才算一致
template <class T, std::size_t N>
bool operator==(const array<T, N>& a, const array<T, N>& b) {
    return mystl::equal(a.begin(), a.end(), b.begin());
}
template <class T, std::size_t N>
bool operator!=(const array<T, N>& a, const array<T, N>& b) { return !(a == b); }

// [f1, l1)和[f2, l2)区间进行逐元素字典比较：遇到首个不匹配项，以此项作为比较结果；否则，按尺寸比较；
template <class T, std::size_t N>
bool operator<(const array<T, N>& a, const array<T, N>& b) {
    return mystl::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
}

// 只要定义一个<操作符，<，>，<=，>=都有了
template <class T, std::size_t N>
bool operator>(const array<T, N>& a, const array<T, N>& b) { return b < a; }

// 和反证法内核一致
template <class T, std::size_t N>
bool operator<=(const array<T, N>& a, const array<T, N>& b) { return !(b < a); }

template <class T, std::size_t N>
bool operator>=(const array<T, N>& a, const array<T, N>& b) { return !(a < b); }

// 泛型算法：
// 容器级交换
template <class T, std::size_t N>
void swap(array<T, N>& a, array<T, N>& b) noexcept(noexcept(a.swap(b))) { a.swap(b); }

}  // namespace mystl

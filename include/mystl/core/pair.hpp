// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// pair：哈希容器 value_type 的基础设施。
#include "type_traits.hpp"
#include "utility.hpp"
namespace mystl {

// 移除引用和 cv 限定符，得到 decay_t<T>，用于 make_pair。
template <class T>
using decay_t = remove_cv_t<remove_reference_t<T>>;

template <class T1, class T2>
struct pair {
    using first_type = T1;
    using second_type = T2;
    T1 first;
    T2 second;
    pair() : first(), second() {}
    pair(const T1& a, const T2& b) : first(a), second(b) {}
    template <class U1, class U2>
    pair(U1&& a, U2&& b) : first(mystl::forward<U1>(a)), second(mystl::forward<U2>(b)) {}
    template <class U1, class U2>
    pair(const pair<U1, U2>& o) : first(o.first), second(o.second) {}
    pair(const pair&) = default;
    pair(pair&&) = default;
    pair& operator=(const pair&) = default;
    pair& operator=(pair&&) = default;
    void swap(pair& o) noexcept {
        // 泛型算法
        mystl::swap(first, o.first);
        mystl::swap(second, o.second);
    }
};

template <class T1, class T2>
pair<decay_t<T1>, decay_t<T2>> make_pair(T1&& a, T2&& b) {
    return pair<decay_t<T1>, decay_t<T2>>(mystl::forward<T1>(a), mystl::forward<T2>(b));
}

template <class T1, class T2>
bool operator==(const pair<T1, T2>& a, const pair<T1, T2>& b) {
    return a.first == b.first && a.second == b.second;
}
template <class T1, class T2>
bool operator!=(const pair<T1, T2>& a, const pair<T1, T2>& b) { return !(a == b); }
template <class T1, class T2>
bool operator<(const pair<T1, T2>& a, const pair<T1, T2>& b) {
    return a.first < b.first || (!(b.first < a.first) && a.second < b.second);
}

}  // namespace mystl

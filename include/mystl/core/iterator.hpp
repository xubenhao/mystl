// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include "utility.hpp"
namespace mystl {

// 语义：++it 向前移动，只保证 *it 安全读取一次
struct input_iterator_tag {};
// 语义：++it 向前移动，*it = value 写入
struct output_iterator_tag {};
// 语义：在 input 基础上，支持 多次通过*it读取
struct forward_iterator_tag : input_iterator_tag {};
// 语义：在 forward 基础上增加 --it（反向移动）
struct bidirectional_iterator_tag : forward_iterator_tag {};
// 语义：在 bidirectional 基础上支持 常数时间任意跳转：it + n、it - n、it[n]、it1 - it2（距离）、< / > / <= / >= 比较。
struct random_access_iterator_tag : bidirectional_iterator_tag {};

// 内置迭代器
template <class Category, class T, class Distance = std::ptrdiff_t, class Pointer = T*, class Reference = T&>
struct iterator {
    using iterator_category = Category;
    using value_type = T;
    using difference_type = Distance;
    using pointer = Pointer;
    using reference = Reference;
};

// 迭代器适配器
template <class Iter>
struct iterator_traits {
    using iterator_category = typename Iter::iterator_category;
    using value_type = typename Iter::value_type;
    using difference_type = typename Iter::difference_type;
    using pointer = typename Iter::pointer;
    using reference = typename Iter::reference;
};

// 偏特化
template <class T>
struct iterator_traits<T*> {
    using iterator_category = random_access_iterator_tag;
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using pointer = T*;
    using reference = T&;
};

// 偏特化
template <class T>
struct iterator_traits<const T*> {
    using iterator_category = random_access_iterator_tag;
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    using pointer = const T*;
    using reference = const T&;
};

// ------------------------------------------------------------------ distance
namespace detail {
template <class InputIt>
typename iterator_traits<InputIt>::difference_type
distance_dispatch(InputIt first, InputIt last, input_iterator_tag) {
    typename iterator_traits<InputIt>::difference_type n = 0;
    while (first != last) { ++first; ++n; }
    return n;
}

template <class RandIt>
typename iterator_traits<RandIt>::difference_type
distance_dispatch(RandIt first, RandIt last, random_access_iterator_tag) {
    return last - first;
}
}  // namespace detail

// 迭代器距离计算泛型算法
template <class InputIt>
typename iterator_traits<InputIt>::difference_type distance(InputIt first, InputIt last) {
    return detail::distance_dispatch(first, last, typename iterator_traits<InputIt>::iterator_category());
}

// ------------------------------------------------------------------- advance
namespace detail {
template <class InputIt, class Dist>
void advance_dispatch(InputIt& it, Dist n, input_iterator_tag) {
    while (n-- > 0) ++it;
}

template <class BidirIt, class Dist>
void advance_dispatch(BidirIt& it, Dist n, bidirectional_iterator_tag) {
    if (n >= 0) { while (n-- > 0) ++it; }
    else        { while (n++ < 0) --it; }
}

template <class RandIt, class Dist>
void advance_dispatch(RandIt& it, Dist n, random_access_iterator_tag) {
    it += n;
}
}  // namespace detail

// 迭代器前进泛型算法
template <class InputIt, class Dist>
void advance(InputIt& it, Dist n) {
    detail::advance_dispatch(it, n, typename iterator_traits<InputIt>::iterator_category());
}

// ----------------------------------------------------------- reverse_iterator
// 基于适配器实现反向迭代器
template <class Iter>
class reverse_iterator {
public:
    using iterator_type = Iter;
    using iterator_category = typename iterator_traits<Iter>::iterator_category;
    using value_type = typename iterator_traits<Iter>::value_type;
    using difference_type = typename iterator_traits<Iter>::difference_type;
    using pointer = typename iterator_traits<Iter>::pointer;
    using reference = typename iterator_traits<Iter>::reference;

    reverse_iterator() : current_() {}
    explicit reverse_iterator(Iter it) : current_(it) {}
    template <class U>
    reverse_iterator(const reverse_iterator<U>& other) : current_(other.base()) {}

    Iter base() const { return current_; }
    reference operator*() const { Iter tmp = current_; return *--tmp; }
    pointer operator->() const { return &(operator*()); }
    reference operator[](difference_type n) const { return *(*this + n); }

    reverse_iterator& operator++() { --current_; return *this; }
    reverse_iterator operator++(int) { auto t = *this; --current_; return t; }
    reverse_iterator& operator--() { ++current_; return *this; }
    reverse_iterator operator--(int) { auto t = *this; ++current_; return t; }

    reverse_iterator operator+(difference_type n) const { return reverse_iterator(current_ - n); }
    reverse_iterator operator-(difference_type n) const { return reverse_iterator(current_ + n); }
    reverse_iterator& operator+=(difference_type n) { current_ -= n; return *this; }
    reverse_iterator& operator-=(difference_type n) { current_ += n; return *this; }
private:
    Iter current_;
};

template <class It1, class It2>
bool operator==(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b) { return a.base() == b.base(); }
template <class It1, class It2>
bool operator!=(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b) { return a.base() != b.base(); }
template <class It1, class It2>
bool operator<(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b) { return b.base() < a.base(); }
template <class It1, class It2>
bool operator>(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b) { return a.base() < b.base(); }
template <class It1, class It2>
bool operator<=(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b) { return !(b < a); }
template <class It1, class It2>
bool operator>=(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b) { return !(a < b); }

template <class It1, class It2>
auto operator-(const reverse_iterator<It1>& a, const reverse_iterator<It2>& b)
    -> decltype(b.base() - a.base()) { return b.base() - a.base(); }

template <class Iter>
reverse_iterator<Iter> operator+(typename reverse_iterator<Iter>::difference_type n, const reverse_iterator<Iter>& it) {
    return reverse_iterator<Iter>(it.base() - n);
}

// -------------------------------------------------------------- move_iterator
// 基于适配器实现移动迭代器
template <class Iter>
class move_iterator {
public:
    using iterator_type = Iter;
    using iterator_category = typename iterator_traits<Iter>::iterator_category;
    using value_type = typename iterator_traits<Iter>::value_type;
    using difference_type = typename iterator_traits<Iter>::difference_type;
    using pointer = Iter;
    using reference = value_type&&;

    move_iterator() : current_() {}
    explicit move_iterator(Iter it) : current_(it) {}
    Iter base() const { return current_; }
    reference operator*() const { return mystl::move(*current_); }

    move_iterator& operator++() { ++current_; return *this; }
    move_iterator operator++(int) { auto t = *this; ++current_; return t; }
    move_iterator& operator--() { --current_; return *this; }
    move_iterator operator--(int) { auto t = *this; --current_; return t; }
    move_iterator operator+(difference_type n) const { return move_iterator(current_ + n); }
    move_iterator operator-(difference_type n) const { return move_iterator(current_ - n); }
    move_iterator& operator+=(difference_type n) { current_ += n; return *this; }
    move_iterator& operator-=(difference_type n) { current_ -= n; return *this; }
    friend bool operator==(const move_iterator& a, const move_iterator& b) { return a.current_ == b.current_; }
    friend bool operator!=(const move_iterator& a, const move_iterator& b) { return a.current_ != b.current_; }
    friend difference_type operator-(const move_iterator& a, const move_iterator& b) { return a.current_ - b.current_; }

private:
    Iter current_;
};

template <class Iter>
move_iterator<Iter> make_move_iterator(Iter it) { return move_iterator<Iter>(it); }

}  // namespace mystl

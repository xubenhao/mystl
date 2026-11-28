// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

#include <cstring>
#include "functional.hpp"
#include "iterator.hpp"
#include "type_traits.hpp"
#include "utility.hpp"

namespace mystl {

// -------------------------------------------------------------------- min/max
template <class T>
constexpr const T& min(const T& a, const T& b) { return b < a ? b : a; }
template <class T>
constexpr const T& max(const T& a, const T& b) { return a < b ? b : a; }

template <class T, class Compare>
constexpr const T& min(const T& a, const T& b, Compare comp) { return comp(b, a) ? b : a; }
template <class T, class Compare>
constexpr const T& max(const T& a, const T& b, Compare comp) { return comp(a, b) ? b : a; }

// ----------------------------------------------------------------------- copy
namespace detail {
// 把[first, last)范围数据拷贝到dest所在区域
template <class In, class Out>
Out copy_impl(In first, In last, Out dest, false_type) {
    while (first != last) { *dest = *first; ++dest; ++first; }
    return dest;
}

template <class T>
T* copy_impl(const T* first, const T* last, T* dest, true_type) {
    if (first != last)
        std::memmove(dest, first, sizeof(T) * static_cast<std::size_t>(last - first));
    return dest + (last - first);
}

template <class T>
T* copy_impl(T* first, T* last, T* dest, true_type) {
    if (first != last)
        std::memmove(dest, first, sizeof(T) * static_cast<std::size_t>(last - first));
    return dest + (last - first);
}

template <class In, class Out>
struct copy_memcpyable : false_type {};

// trivially copyable = 这个对象就是一段纯数据，拷字节就是拷对象：可以用 memcpy/memmove 替代拷贝构造
template <class T>
struct copy_memcpyable<T*, T*> : integral_constant<bool, is_trivially_copyable<T>::value> {};

template <class T>
struct copy_memcpyable<const T*, T*> : integral_constant<bool, is_trivially_copyable<T>::value> {};
}  // namespace detail

// 泛型算法：
// 1.利用特性萃取规划不同分支
// 2.支持高速特性走高速通道；不支持高速特性走保守通道
template <class In, class Out>
Out copy(In first, In last, Out dest) {
    return detail::copy_impl(first, last, dest, detail::copy_memcpyable<In, Out>());
}

// move本身已是高速通道，无需继续划分
template <class In, class Out>
Out move(In first, In last, Out dest) {
    while (first != last) { *dest = mystl::move(*first); ++dest; ++first; }
    return dest;
}

// 反向版本
template <class Bidir1, class Bidir2>
Bidir2 copy_backward(Bidir1 first, Bidir1 last, Bidir2 d_last) {
    while (first != last) *(--d_last) = *(--last);
    return d_last;
}

// 反向版本
template <class Bidir1, class Bidir2>
Bidir2 move_backward(Bidir1 first, Bidir1 last, Bidir2 d_last) {
    while (first != last) *(--d_last) = mystl::move(*(--last));
    return d_last;
}

// ------------------------------------------------------------------ fill/equal
// 把[first, last)区间内元素全部设置为指定值
template <class ForwardIt, class T>
void fill(ForwardIt first, ForwardIt last, const T& value) {
    for (; first != last; ++first) *first = value;
}

// 把first开始的n个元素全部设置为指定值
template <class OutIt, class Size, class T>
OutIt fill_n(OutIt first, Size n, const T& value) {
    for (; n > 0; --n, ++first) *first = value;
    return first;
}

// 验证[first1, last1)区间内元素和从first2开始的元素是否一致；使用者保证first2开始处包含足够元素；
template <class It1, class It2>
bool equal(It1 first1, It1 last1, It2 first2) {
    for (; first1 != last1; ++first1, ++first2)
        if (!(*first1 == *first2)) return false;
    return true;
}

// [f1, l1)和[f2, l2)区间进行逐元素字典比较：遇到首个不匹配项，以此项作为比较结果；否则，按尺寸比较；
template <class It1, class It2>
bool lexicographical_compare(It1 f1, It1 l1, It2 f2, It2 l2) {
    for (; f1 != l1 && f2 != l2; ++f1, ++f2) {
        if (*f1 < *f2) return true;
        if (*f2 < *f1) return false;
    }
    return f1 == l1 && f2 != l2;
}

// 交换迭代器代表的元素
template <class It1, class It2>
void iter_swap(It1 a, It2 b) {
    mystl::swap(*a, *b);
}

// ------------------------------------------------------------------------ heap
// to do:
namespace detail {
// 向上调节：hole代表元素和其父可能不满足一致性约束
// 性能优化：采用move来转移，最终位置确定后，再通过move放置
template <class RandIt, class Distance, class T, class Compare>
void push_heap_helper(RandIt first, Distance hole, Distance top, T value, Compare& comp) {
    Distance parent = (hole - 1) / 2;
    // 确实不满足
    while (hole > top && comp(*(first + parent), value)) {
        // 父元素下来
        *(first + hole) = mystl::move(*(first + parent));
        // 以父位置为基准继续检测
        hole = parent;
        parent = (hole - 1) / 2;
    }
    // hole是value可安全放置位置
    *(first + hole) = mystl::move(value);
}

// 对以hole为根子树，只有hole和其孩子可能不满足一致性约束，通过调节使得子树所有节点均满足一致性约束
// first是底层存储首元素迭代器
// hole是子树根位置索引，也是调节起点
// top是子树根索引
// len是子树元素尾后元素索引
// value是hole目前元素
template <class RandIt, class Distance, class T, class Compare>
void sift_down_helper(RandIt first, Distance hole, Distance top, Distance len, T value, Compare& comp) {
    // 调节过程始终满足一致性约束：hole代表位置是空槽--无元素，抛开这个空槽，其余位置均满足一致性约束。
    // hole和其父，hole和其子均可能不满足一致性约束
    // 先调节到底层依据一致性，此时，只有hole和其父可能不满足一致性约束
    // 再向上，最终让所有节点均满足一致性约束
    Distance child = 2 * hole + 2;
    while (child < len) {
        if (comp(*(first + child), *(first + (child - 1)))) --child;  // 选较大子节点
        *(first + hole) = mystl::move(*(first + child));
        hole = child;
        child = 2 * hole + 2;
    }
    if (child == len) {  
        *(first + hole) = mystl::move(*(first + (child - 1)));
        hole = child - 1;
    }
    // 此时空槽位于最底层，把老的尾元素放到此位置可能引起此位置和父可能不满足一致性约束，所以需要一个向上调节
    // 此时只有hole和其父节点可能不满足一致性约束，向上调节
    // 看似先向下一轮，再向上一轮。但由于尾元素本来就位于最底层，所以，期望这次向上调节很快可以结束。
    push_heap_helper(first, hole, top, mystl::move(value), comp);
}

}  // namespace detail

// 只有尾元素和其父可能不满足一致性约束，向上调节
template <class RandIt, class Compare>
void push_heap(RandIt first, RandIt last, Compare comp) {
    using Distance = typename iterator_traits<RandIt>::difference_type;
    using T = typename iterator_traits<RandIt>::value_type;
    Distance len = last - first;
    if (len < 2) return;
    T value = mystl::move(*(last - 1));
    detail::push_heap_helper(first, len - 1, static_cast<Distance>(0), mystl::move(value), comp);
}

template <class RandIt>
void push_heap(RandIt first, RandIt last) {
    using T = typename iterator_traits<RandIt>::value_type;
    push_heap(first, last, less<T>());
}

// 相比标准的：1.尾元素放首位置；2.尺寸-1；3.从首和其孩子开始进行向下调节，提供语义正确性能更优实现
template <class RandIt, class Compare>
void pop_heap(RandIt first, RandIt last, Compare comp) {
    using Distance = typename iterator_traits<RandIt>::difference_type;
    using T = typename iterator_traits<RandIt>::value_type;
    if (last - first < 2) return;
    // 1.存储旧的尾元素
    T value = mystl::move(*(last - 1));
    // 首元素放到尾部+外部c_.pop_back();，完成首元素移除
    *(last - 1) = mystl::move(*first);
    // 对以hole为根子树，只有hole和其孩子可能不满足一致性约束，通过调节使得子树所有节点均满足一致性约束
    detail::sift_down_helper(first, 
        static_cast<Distance>(0), 
        static_cast<Distance>(0), (last - 1) - first, 
        mystl::move(value), comp);
}

template <class RandIt>
void pop_heap(RandIt first, RandIt last) {
    using T = typename iterator_traits<RandIt>::value_type;
    pop_heap(first, last, less<T>());
}

// 建堆
template <class RandIt, class Compare>
void make_heap(RandIt first, RandIt last, Compare comp) {
    using Distance = typename iterator_traits<RandIt>::difference_type;
    using T = typename iterator_traits<RandIt>::value_type;
    Distance len = last - first;
    if (len < 2) return;
    for (Distance parent = (len - 2) / 2;; --parent) {
        T value = mystl::move(*(first + parent));
        // 对以parent为根子树，只有parent和其孩子可能不满足一致性约束，通过调节使得子树所有节点均满足一致性约束
        detail::sift_down_helper(
            first,
            parent, 
            parent, len, 
            mystl::move(value), comp);
        if (parent == 0) return;
    }
}

template <class RandIt>
void make_heap(RandIt first, RandIt last) {
    using T = typename iterator_traits<RandIt>::value_type;
    make_heap(first, last, less<T>());
}

}  // namespace mystl

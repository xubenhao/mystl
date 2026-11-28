// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

#include <cstring>
#include "allocator.hpp"
#include "iterator.hpp"
#include "type_traits.hpp"
#include "utility.hpp"

namespace mystl {
namespace detail {
// 利用特性萃取判断迭代器底层类型是否可用 memcpy 进行拷贝
template <class In, class Out>
struct is_memcpyable : false_type {};
template <class T>
struct is_memcpyable<T*, T*> : integral_constant<bool, is_trivially_copyable<T>::value> {};
template <class T>
struct is_memcpyable<const T*, T*> : integral_constant<bool, is_trivially_copyable<T>::value> {};

// ------------------------------------------------------------------ destroy_a
// 无需逐个元素析构
template <class Alloc, class ForwardIt>
void destroy_a_impl(Alloc&, ForwardIt, ForwardIt, true_type) {}

// 逐个元素析构
template <class Alloc, class ForwardIt>
void destroy_a_impl(Alloc& a, ForwardIt first, ForwardIt last, false_type) {
    for (; first != last; ++first)
        allocator_traits<Alloc>::destroy(a, &*first);
}

// 析构[first, last)区间内的元素
template <class Alloc, class ForwardIt>
void destroy_a(Alloc& a, ForwardIt first, ForwardIt last) {
    using T = typename iterator_traits<ForwardIt>::value_type;
    destroy_a_impl(a, first, last, integral_constant<bool, is_trivially_destructible<T>::value>());
}

// --------------------------------------------------------- uninitialized_copy_a
// uninitialized_copy_a_impl：将[first, last)区间内的元素逐个拷贝构造到以dest为起点的未初始化内存上
template <class Alloc, class InputIt, class ForwardIt>
ForwardIt uninitialized_copy_a_impl(Alloc& a, InputIt first, InputIt last, ForwardIt dest, false_type) {
    ForwardIt cur = dest;
    try {
        for (; first != last; ++first, ++cur)
            allocator_traits<Alloc>::construct(a, &*cur, *first);
        return cur;
    } catch (...) {
        // 拷贝构造失败，已构造的元素需要析构
        destroy_a(a, dest, cur);
        throw;
    }
}

// uninitialized_copy_a_impl：通过内存拷贝实现将[first, last)区间内的元素拷贝到以dest为起点的未初始化内存上
template <class Alloc, class T>
T* uninitialized_copy_a_impl(Alloc&, const T* first, const T* last, T* dest, true_type) {
    if (first != last)
        std::memmove(dest, first, sizeof(T) * static_cast<std::size_t>(last - first));
    return dest + (last - first);
}

// uninitialized_copy_a_impl：通过内存拷贝实现将[first, last)区间内的元素拷贝到以dest为起点的未初始化内存上
template <class Alloc, class T>
T* uninitialized_copy_a_impl(Alloc&, T* first, T* last, T* dest, true_type) {
    if (first != last)
        std::memmove(dest, first, sizeof(T) * static_cast<std::size_t>(last - first));
    return dest + (last - first);
}

// 泛型算法uninitialized_copy_a：将[first, last)区间内的元素拷贝到以dest为起点的未初始化内存上
template <class Alloc, class InputIt, class ForwardIt>
ForwardIt uninitialized_copy_a(Alloc& a, InputIt first, InputIt last, ForwardIt dest) {
    return uninitialized_copy_a_impl(a, first, last, dest, is_memcpyable<InputIt, ForwardIt>());
}

// --------------------------------------------------------- uninitialized_move_a
// uninitialized_move_a_impl：将[first, last)区间内的元素逐个移动构造到以dest为起点的未初始化内存上
template <class Alloc, class InputIt, class ForwardIt>
ForwardIt uninitialized_move_a_impl(Alloc& a, InputIt first, InputIt last, ForwardIt dest, false_type) {
    ForwardIt cur = dest;
    try {
        for (; first != last; ++first, ++cur)
            allocator_traits<Alloc>::construct(a, &*cur, mystl::move(*first));
        return cur;
    } catch (...) {
        destroy_a(a, dest, cur);
        throw;
    }
}

// uninitialized_move_a_impl：通过内存拷贝实现将[first, last)区间内的元素移动到以dest为起点的未初始化内存上
template <class Alloc, class T>
T* uninitialized_move_a_impl(Alloc&, T* first, T* last, T* dest, true_type) {
    if (first != last)
        std::memmove(dest, first, sizeof(T) * static_cast<std::size_t>(last - first));
    return dest + (last - first);
}

// 泛型算法uninitialized_move_a：将[first, last)区间内的元素移动到以dest为起点的未初始化内存上
template <class Alloc, class InputIt, class ForwardIt>
ForwardIt uninitialized_move_a(Alloc& a, InputIt first, InputIt last, ForwardIt dest) {
    return uninitialized_move_a_impl(a, first, last, dest, is_memcpyable<InputIt, ForwardIt>());
}

// ------------------------------------------- uninitialized_move_if_noexcept_a
// vector 重新分配的核心：可移动且不抛 -> 移动；否则 -> 拷贝，维持强异常安全。
// 1.如果T类型保证含不抛异常的移动构造，则直接移动构造。
// 2.如果T类型否则拷贝构造，维持强异常安全。
template <class Alloc, class InputIt, class ForwardIt>
ForwardIt uninitialized_move_if_noexcept_a(Alloc& a, InputIt first, InputIt last, ForwardIt dest) {
    ForwardIt cur = dest;
    try {
        for (; first != last; ++first, ++cur)
            allocator_traits<Alloc>::construct(a, &*cur, mystl::move_if_noexcept(*first));
        return cur;
    } catch (...) {
        // 能产生异常只能是采用拷贝来转移的。这样只需对已转移元素逐个析构即可，原始区域内元素依然有效。
        destroy_a(a, dest, cur);
        throw;
    }
}

// ---------------------------------------------------------- uninitialized_fill
// uninitialized_fill_a：将[first, last)区间内的元素逐个拷贝构造为value
template <class Alloc, class ForwardIt, class T>
void uninitialized_fill_a(Alloc& a, ForwardIt first, ForwardIt last, const T& value) {
    ForwardIt cur = first;
    try {
        for (; cur != last; ++cur)
            allocator_traits<Alloc>::construct(a, &*cur, value);
    } catch (...) {
        destroy_a(a, first, cur);
        throw;
    }
}

// 将[first, first + n)区间内的元素逐个拷贝构造为value
template <class Alloc, class ForwardIt, class Size, class T>
ForwardIt uninitialized_fill_n_a(Alloc& a, ForwardIt first, Size n, const T& value) {
    ForwardIt cur = first;
    try {
        for (; n > 0; --n, ++cur)
            allocator_traits<Alloc>::construct(a, &*cur, value);
        return cur;
    } catch (...) {
        destroy_a(a, first, cur);
        throw;
    }
}

}  // namespace detail
}  // namespace mystl

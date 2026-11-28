// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <new>
#include "utility.hpp"

namespace mystl {
// 内置分配器
template <class T>
class allocator {
public:
    using value_type = T;
    using pointer = T*;
    using const_pointer = const T*;
    using reference = T&;
    using const_reference = const T&;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    // 基于用于分配T类型对象的分配器取得用于分配U类型对象的分配器
    template <class U>
    struct rebind { using other = allocator<U>; };
    allocator() noexcept = default;
    template <class U>
    allocator(const allocator<U>&) noexcept {}
    // 进行存储空间分配
    pointer allocate(size_type n) {
        if (n > max_size()) throw std::bad_alloc();
        return static_cast<pointer>(::operator new(n * sizeof(T)));
    }
    // 进行存储空间释放
    void deallocate(pointer p, size_type) noexcept { ::operator delete(p); }
    // place new：在p指向内存区域执行U的构造
    template <class U, class... Args>
    void construct(U* p, Args&&... args) {
        ::new (static_cast<void*>(p)) U(mystl::forward<Args>(args)...);
    }
    // 在p指向内存区域执行U的析构
    template <class U>
    void destroy(U* p) { p->~U(); }
    // 最多可分配的类型实例数
    size_type max_size() const noexcept { return static_cast<size_type>(-1) / sizeof(T); }
};

template <class T, class U>
bool operator==(const allocator<T>&, const allocator<U>&) noexcept { return true; }
template <class T, class U>
bool operator!=(const allocator<T>&, const allocator<U>&) noexcept { return false; }
// ------------------------------------------------------------- allocator_traits
// 外部容器使用分配器的接口，充当分配器适配器角色
template <class Alloc>
struct allocator_traits {
    using allocator_type = Alloc;
    using value_type = typename Alloc::value_type;
    using pointer = value_type*;
    using const_pointer = const value_type*;
    using size_type = std::size_t;
    // 从Alloc分配器取得用于分配T类型的分配器
    template <class T>
    using rebind_alloc = typename Alloc::template rebind<T>::other;
    // 分配存储空间
    static pointer allocate(Alloc& a, size_type n) { return a.allocate(n); }
    // 存储空间释放
    static void deallocate(Alloc& a, pointer p, size_type n) { a.deallocate(p, n); }
    // place new:在p指向的内存区域执行T的构造
    template <class T, class... Args>
    static void construct(Alloc& a, T* p, Args&&... args) {
        (void)a;
        ::new (static_cast<void*>(p)) T(mystl::forward<Args>(args)...);
    }
    // 在p指向的内存区域执行T的析构
    template <class T>
    static void destroy(Alloc& a, T* p) {
        (void)a;
        p->~T();
    }
    // 允许分配的最大实例数
    static size_type max_size(const Alloc&) noexcept {
        return static_cast<size_type>(-1) / sizeof(value_type);
    }
};

}  // namespace mystl

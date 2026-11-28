// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// list：带头结点的双向循环链表。
// - splice 为纯指针重链：整表 splice O(1)；区间 splice 因维护 size_ 需 O(距离) 计数；
// - sort 为自底向上的归并排序（链表内就地重链，不分配新节点）；
// - 节点经由 rebind 后的节点分配器分配。
#include <cstddef>
#include <initializer_list>
#include "../core/algorithm.hpp"
#include "../core/allocator.hpp"
#include "../core/functional.hpp"
#include "../core/iterator.hpp"
#include "../core/type_traits.hpp"
#include "../core/utility.hpp"
#include "vector.hpp"

namespace mystl {
namespace detail {
// 双向链表节点
struct list_node_base {
    list_node_base* prev;
    list_node_base* next;
};

// 包含值的双向链表节点
template <class T>
struct list_node : list_node_base {
    T value;
    // 构造值
    template <class... Args>
    list_node(Args&&... args) : value(mystl::forward<Args>(args)...) {}
};

}  // namespace detail

template <class T, class Alloc = allocator<T>>
class list {
    using base = detail::list_node_base;
    using node = detail::list_node<T>;
public:
    using value_type = T;
    using allocator_type = Alloc;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;

    template <bool Const>
    class iterator_impl {
    public:
        using iterator_category = bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = conditional_t<Const, const T*, T*>;
        using reference = conditional_t<Const, const T&, T&>;
        iterator_impl() : p_(nullptr) {}
        explicit iterator_impl(base* p) : p_(p) {}
        // iterator -> const_iterator 隐式转换
        template <bool C2, class = enable_if_t<Const && !C2>>
        iterator_impl(const iterator_impl<C2>& other) : p_(other.node_ptr()) {}
        reference operator*() const { return static_cast<node*>(p_)->value; }
        pointer operator->() const { return &(static_cast<node*>(p_)->value); }

        iterator_impl& operator++() { p_ = p_->next; return *this; }
        iterator_impl operator++(int) { auto t = *this; p_ = p_->next; return t; }
        iterator_impl& operator--() { p_ = p_->prev; return *this; }
        iterator_impl operator--(int) { auto t = *this; p_ = p_->prev; return t; }
        template <bool C2>
        bool operator==(const iterator_impl<C2>& o) const { return p_ == o.p_; }
        template <bool C2>
        bool operator!=(const iterator_impl<C2>& o) const { return p_ != o.p_; }
        base* node_ptr() const { return p_; }
    private:
        base* p_;
    };

    using iterator = iterator_impl<false>;
    using const_iterator = iterator_impl<true>;
    using reverse_iterator = mystl::reverse_iterator<iterator>;
    using const_reverse_iterator = mystl::reverse_iterator<const_iterator>;

private:
    // 分配器特性萃取
    using alloc_traits = allocator_traits<Alloc>;
    // 基于Alloc得到用于分配node的分配器
    using node_alloc = typename alloc_traits::template rebind_alloc<node>;
    using node_traits = allocator_traits<node_alloc>;
    // 哨兵节点
    base sentinel_;
    // 链表元素数
    size_type size_ = 0;
    node_alloc alloc_;
    void init() noexcept {
        sentinel_.prev = &sentinel_;
        sentinel_.next = &sentinel_;
    }

    template <class... Args>
    node* create_node(Args&&... args) {
        // 分配一个node所需内存区域
        node* p = node_traits::allocate(alloc_, 1);
        try {
            // node构造
            node_traits::construct(alloc_, p, mystl::forward<Args>(args)...);
        } catch (...) {
            node_traits::deallocate(alloc_, p, 1);
            throw;
        }
        return p;
    }

    void destroy_node(node* p) {
        // 析构
        node_traits::destroy(alloc_, p);
        // 释放内存
        node_traits::deallocate(alloc_, p, 1);
    }

    // 纯指针重链，将 [first, last) 摘到 pos 之前（不维护计数）。
    static void transfer(base* pos, base* first, base* last) noexcept {
        // sen x p2 |p3 p4| p5 ^
        if (pos == last) return;
        last->prev->next = pos;
        first->prev->next = last;
        pos->prev->next = first;
        base* tmp = pos->prev;
        pos->prev = last->prev;
        last->prev = first->prev;
        first->prev = tmp;
    }

public:
    // -------------------------------------------------------------- 构造/析构
    list() : list(Alloc()) {}
    struct node_alloc_tag {};
    // 初始化
    list(node_alloc_tag, const node_alloc& a) : alloc_(a) { init(); }
    // 默认初始化
    explicit list(const Alloc& a) : alloc_(a) { init(); }
    // 列表含n个默认构造元素节点
    explicit list(size_type n, const Alloc& a = Alloc()) : alloc_(a) {
        init();
        for (size_type i = 0; i < n; ++i) emplace_back();
    }
    // 列表含n个值为value的元素节点
    list(size_type n, const T& value, const Alloc& a = Alloc()) : alloc_(a) {
        init();
        insert(end(), n, value);
    }
    // 列表含由[first, last)内元素构成的等量节点
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    list(InputIt first, InputIt last, const Alloc& a = Alloc()) : alloc_(a) {
        init();
        for (; first != last; ++first) push_back(*first);
    }
    list(const list& other) : alloc_(other.alloc_) {
        init();
        for (const T& v : other) push_back(v);
    }
    list(list&& other) noexcept : alloc_(mystl::move(other.alloc_)) {
        if (other.empty()) {
            init();
        } else {
            sentinel_.next = other.sentinel_.next;
            sentinel_.prev = other.sentinel_.prev;
            sentinel_.next->prev = &sentinel_;
            sentinel_.prev->next = &sentinel_;
            size_ = other.size_;
            other.init();
            other.size_ = 0;
        }
    }
    list(std::initializer_list<T> il, const Alloc& a = Alloc()) : alloc_(a) {
        init();
        insert(end(), il.begin(), il.end());
    }
    ~list() {
        base* p = sentinel_.next;
        while (p != &sentinel_) {
            base* next = p->next;
            destroy_node(static_cast<node*>(p));
            p = next;
        }
    }
    // ------------------------------------------------------------------ 赋值
    list& operator=(const list& other) {
        if (this != &other) assign(other.begin(), other.end());
        return *this;
    }
    list& operator=(list&& other) noexcept {
        if (this != &other) {
            clear();
            if (other.empty()) {
                init();
            } else {
                sentinel_.next = other.sentinel_.next;
                sentinel_.prev = other.sentinel_.prev;
                sentinel_.next->prev = &sentinel_;
                sentinel_.prev->next = &sentinel_;
                size_ = other.size_;
                other.init();
                other.size_ = 0;
            }
            alloc_ = mystl::move(other.alloc_);
        }
        return *this;
    }
    list& operator=(std::initializer_list<T> il) {
        assign(il.begin(), il.end());
        return *this;
    }
    // 严格将链表设置为由n个值为value的元素构成
    void assign(size_type n, const T& value) {
        iterator it = begin();
        for (; it != end() && n > 0; ++it, --n) *it = value;
        if (n > 0) insert(end(), n, value);
        else erase(it, end());
    }
    // 只有InputIt不是整型该函数才会出现在候选集合
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    void assign(InputIt first, InputIt last) {
        iterator it = begin();
        for (; it != end() && first != last; ++it, ++first) *it = *first;
        if (first == last) erase(it, end());
        else for (; first != last; ++first) push_back(*first);
    }
    // 分配器
    allocator_type get_allocator() const { return allocator_type(alloc_); }
    // ---------------------------------------------------------------- 迭代器
    // 首元素迭代器
    iterator begin() noexcept { return iterator(sentinel_.next); }
    const_iterator begin() const noexcept {
        return const_iterator(const_cast<base*>(sentinel_.next));
    }
    const_iterator cbegin() const noexcept { return begin(); }
    // 尾后元素迭代器
    iterator end() noexcept { return iterator(&sentinel_); }
    const_iterator end() const noexcept {
        return const_iterator(const_cast<base*>(&sentinel_));
    }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    // ------------------------------------------------------------------ 容量
    bool empty() const noexcept { return size_ == 0; }
    size_type size() const noexcept { return size_; }
    // -------------------------------------------------------------- 元素访问
    // 首元素引用
    reference front() { return *begin(); }
    const_reference front() const { return *begin(); }
    // 尾元素引用
    reference back() { return *(--end()); }
    const_reference back() const { return *(--end()); }
    // ------------------------------------------------------------------ 修改
    // 按参数构造新节点，新节点插入到尾部（新节点下个节点是原目标节点）
    template <class... Args>
    reference emplace_back(Args&&... args) {
        return *insert_node(&sentinel_, create_node(mystl::forward<Args>(args)...));
    }
    // 按参数构造新节点，新节点插入到首部（新节点下个节点是原目标节点）
    template <class... Args>
    reference emplace_front(Args&&... args) {
        return *insert_node(sentinel_.next, create_node(mystl::forward<Args>(args)...));
    }
    // 按参数构造新节点，插入到目标位置（新节点下个节点是原目标节点）
    template <class... Args>
    iterator emplace(const_iterator pos, Args&&... args) {
        return insert_node(pos.node_ptr(), create_node(mystl::forward<Args>(args)...));
    }
    // 构造新节点，插入尾部（节点内值按拷贝构造）
    void push_back(const T& v) { emplace_back(v); }
    // 构造新节点，插入尾部（节点内值按移动构造）
    void push_back(T&& v) { emplace_back(mystl::move(v)); }
    // 构造新节点，插入首部（节点内值按拷贝构造）
    void push_front(const T& v) { emplace_front(v); }
    // 构造新节点，插入首部（节点内值按移动构造）
    void push_front(T&& v) { emplace_front(mystl::move(v)); }
    // 移除尾节点
    void pop_back() { erase_iterator(iterator(sentinel_.prev)); }
    // 移除首节点
    void pop_front() { erase_iterator(iterator(sentinel_.next)); }
    // 构造新节点，插入目标位置
    iterator insert(const_iterator pos, const T& value) {
        return insert_node(pos.node_ptr(), create_node(value));
    }
    iterator insert(const_iterator pos, T&& value) {
        return insert_node(pos.node_ptr(), create_node(mystl::move(value)));
    }
    // 构造n个新节点，分别插入同一目标位置
    iterator insert(const_iterator pos, size_type n, const T& value) {
        iterator result(pos.node_ptr());
        bool first = true;
        for (size_type i = 0; i < n; ++i) {
            iterator it = insert_node(pos.node_ptr(), create_node(value));
            if (first) { result = it; first = false; }
        }
        return result;
    }
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    iterator insert(const_iterator pos, InputIt first, InputIt last) {
        iterator result(pos.node_ptr());
        bool flag = true;
        for (; first != last; ++first) {
            iterator it = insert_node(pos.node_ptr(), create_node(*first));
            if (flag) { result = it; flag = false; }
        }
        return result;
    }
    iterator insert(const_iterator pos, std::initializer_list<T> il) {
        return insert(pos, il.begin(), il.end());
    }
    // 移除目标位置元素，返回指向目标位置新迭代器
    iterator erase(const_iterator pos) { return erase_iterator(iterator(pos.node_ptr())); }
    iterator erase(const_iterator first, const_iterator last) {
        base* f = first.node_ptr();
        base* l = last.node_ptr();
        base* p = f;
        while (p != l) {
            base* next = p->next;
            unlink(p);
            destroy_node(static_cast<node*>(p));
            --size_;
            p = next;
        }
        return iterator(l);
    }
    // 清理
    void clear() noexcept {
        base* p = sentinel_.next;
        while (p != &sentinel_) {
            base* next = p->next;
            destroy_node(static_cast<node*>(p));
            p = next;
        }
        init();
        size_ = 0;
    }
    // 保证链表元素节点恰好n个，多的移除，不足的插入（元素值默认构造）
    void resize(size_type n) {
        iterator it = begin();
        size_type i = 0;
        for (; it != end() && i < n; ++it, ++i) {}
        if (i < n) {
            for (; i < n; ++i) emplace_back();
        } else {
            erase(it, end());
        }
    }
    void resize(size_type n, const T& value) {
        iterator it = begin();
        size_type i = 0;
        for (; it != end() && i < n; ++it, ++i) {}
        if (i < n) insert(end(), n - i, value);
        else erase(it, end());
    }
    // 泛型算法：交换
    void swap(list& other) noexcept {
        if (this == &other) return;
        mystl::swap(size_, other.size_);
        mystl::swap(alloc_, other.alloc_);
        base* tn = sentinel_.next;
        base* tp = sentinel_.prev;
        sentinel_.next = other.sentinel_.next;
        sentinel_.prev = other.sentinel_.prev;
        other.sentinel_.next = tn;
        other.sentinel_.prev = tp;
        // 修复首尾节点与哨兵之间的回指；空表退化为自环。
        if (sentinel_.next == &other.sentinel_) init();
        else { sentinel_.next->prev = &sentinel_; sentinel_.prev->next = &sentinel_; }
        if (other.sentinel_.next == &sentinel_) other.init();
        else { other.sentinel_.next->prev = &other.sentinel_; other.sentinel_.prev->next = &other.sentinel_; }
    }

    // ---------------------------------------------------------------- splice
    // 整表 splice：O(1)。
    void splice(const_iterator pos, list& other) noexcept {
        if (!other.empty()) {
            // 把other所有元素转移到目标位置
            transfer(pos.node_ptr(), other.sentinel_.next, &other.sentinel_);
            size_ += other.size_;
            // 被转移链表没元素了
            other.size_ = 0;
        }
    }
    void splice(const_iterator pos, list&& other) noexcept { splice(pos, other); }
    // 单元素 splice：O(1)。
    void splice(const_iterator pos, list& other, const_iterator it) noexcept {
        base* b = it.node_ptr();
        if (pos.node_ptr() == b || pos.node_ptr() == b->next) return;
        // 把来自other的it转移到本链表目标位置
        transfer(pos.node_ptr(), b, b->next);
        if (this != &other) { ++size_; --other.size_; }
    }
    void splice(const_iterator pos, list&& other, const_iterator it) noexcept {
        splice(pos, other, it);
    }
    // 把other的[first, last)插入本链表目标位置
    // 区间 splice：因维护 size 需要 O(距离) 计数（同 libstdc++）。
    void splice(const_iterator pos, list& other, const_iterator first, const_iterator last) noexcept {
        if (first == last) return;
        if (this != &other) {
            size_type n = static_cast<size_type>(mystl::distance(first, last));
            size_ += n;
            other.size_ -= n;
        }
        transfer(pos.node_ptr(), first.node_ptr(), last.node_ptr());
    }
    void splice(const_iterator pos, list&& other, const_iterator first, const_iterator last) noexcept {
        splice(pos, other, first, last);
    }
    // --------------------------------------------------------------- 其他操作
    // 一次性找到所有值为value的节点，将其从链表移除
    void remove(const T& value) {
        for (iterator it = begin(); it != end();) {
            if (*it == value) it = erase(it);
            else ++it;
        }
    }
    // 一次性找到所有pred判定为true的节点，将其从链表移除
    template <class Pred>
    void remove_if(Pred pred) {
        for (iterator it = begin(); it != end();) {
            if (pred(*it)) it = erase(it);
            else ++it;
        }
    }
    void unique() { unique(equal_to<T>()); }
    // 将链表中相邻节点值通过pred检测为一致的只保留一个
    template <class Pred>
    void unique(Pred pred) {
        iterator first = begin();
        iterator last = end();
        if (first == last) return;
        iterator next = first;
        while (++next != last) {
            if (pred(*first, *next)) erase(next);
            else first = next;
            next = first;
        }
    }

    void merge(list& other) { merge(other, less<T>()); }
    void merge(list&& other) { merge(other, less<T>()); }
    template <class Compare>
    void merge(list&& other, Compare comp) { merge(other, comp); }
    // 归并两个有序链表（假定均已按 comp 排序）。
    template <class Compare>
    void merge(list& other, Compare comp) {
        if (this == &other) return;
        iterator f1 = begin();
        iterator l1 = end();
        iterator f2 = other.begin();
        iterator l2 = other.end();
        while (f1 != l1 && f2 != l2) {
            if (comp(*f2, *f1)) {
                iterator next = f2;
                ++next;
                transfer(f1.node_ptr(), f2.node_ptr(), next.node_ptr());
                f2 = next;
            } else {
                ++f1;
            }
        }
        if (f2 != l2) transfer(l1.node_ptr(), f2.node_ptr(), l2.node_ptr());
        size_ += other.size_;
        other.size_ = 0;
    }

    void sort() { sort(less<T>()); }
    template <class Compare>
    void sort(Compare comp) {
        if (size_ < 2) {
            return;
        }
        // 与当前链表使用相同的节点分配器
        list right(node_alloc_tag{}, alloc_);
        // 找到中间位置，将链表划分为前后两半
        iterator mid = begin();
        mystl::advance(mid, static_cast<difference_type>(size_ / 2));
        // 当前链表保留前半段，right 接收后半段
        right.splice(right.end(), *this, mid, end());
        // 分别排序前后两半
        sort(comp);
        right.sort(comp);
        // 当前链表是有序的前半段，right 是有序的后半段
        // 稳定归并后，结果保存在当前链表中
        merge(right, comp);
    }

    void reverse() noexcept {
        base* p = &sentinel_;
        do {
            mystl::swap(p->next, p->prev);
            p = p->prev;
        } while (p != &sentinel_);
    }

private:
    // 在目标位置插入n（n成为目标位置新的节点，原节点此时位于其后面）
    iterator insert_node(base* pos, node* n) noexcept {
        n->next = pos;
        n->prev = pos->prev;
        pos->prev->next = n;
        pos->prev = n;
        ++size_;
        return iterator(n);
    }
    // 移除目标位置元素，返回新的目标位置迭代器
    iterator erase_iterator(iterator it) noexcept {
        base* p = it.node_ptr();
        base* next = p->next;
        unlink(p);
        destroy_node(static_cast<node*>(p));
        --size_;
        return iterator(next);
    }

    static void unlink(base* p) noexcept {
        p->prev->next = p->next;
        p->next->prev = p->prev;
    }
};

// ------------------------------------------------------------- 关系运算符
template <class T, class Alloc>
bool operator==(const list<T, Alloc>& a, const list<T, Alloc>& b) {
    return a.size() == b.size() && mystl::equal(a.begin(), a.end(), b.begin());
}
template <class T, class Alloc>
bool operator!=(const list<T, Alloc>& a, const list<T, Alloc>& b) { return !(a == b); }
template <class T, class Alloc>
bool operator<(const list<T, Alloc>& a, const list<T, Alloc>& b) {
    return mystl::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
}
template <class T, class Alloc>
bool operator>(const list<T, Alloc>& a, const list<T, Alloc>& b) { return b < a; }
template <class T, class Alloc>
bool operator<=(const list<T, Alloc>& a, const list<T, Alloc>& b) { return !(b < a); }
template <class T, class Alloc>
bool operator>=(const list<T, Alloc>& a, const list<T, Alloc>& b) { return !(a < b); }
template <class T, class Alloc>
void swap(list<T, Alloc>& a, list<T, Alloc>& b) noexcept { a.swap(b); }

}  // namespace mystl

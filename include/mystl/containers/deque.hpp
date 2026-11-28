// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// deque：分段连续缓冲（map + 定长 chunk）。
// - map 为指向 chunk 的指针数组，预留中部空位，push 两端均摊 O(1)；
// - 中段 insert/erase 选择较短一侧搬移；
// - 随机访问迭代器跨 chunk 寻址。
#include <cstddef>
#include <initializer_list>
#include <stdexcept>

#include "../core/algorithm.hpp"
#include "../core/allocator.hpp"
#include "../core/iterator.hpp"
#include "../core/type_traits.hpp"
#include "../core/uninitialized.hpp"
#include "../core/utility.hpp"
namespace mystl {

template <class T, class Alloc = allocator<T>>
class deque {
public:
    using value_type = T;
    using allocator_type = Alloc;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    // 每个 chunk 的字节数约 512B，大对象每 chunk 一个元素。
    static constexpr size_type buffer_size() noexcept {
        return sizeof(T) < 512 ? static_cast<size_type>(512 / sizeof(T)) : static_cast<size_type>(1);
    }

    template <class Ptr, class Ref>
    class iterator_impl {
    public:
        using iterator_category = random_access_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = Ptr;
        using reference = Ref;
        using map_pointer = T**;
        // 迭代位置元素
        T* cur = nullptr;
        // 块内首元素
        T* first = nullptr;
        // 块内尾后位置
        T* last = nullptr;
        // 槽位指针
        map_pointer node = nullptr;
        iterator_impl() = default;
        iterator_impl(T* c, map_pointer n) : cur(c), first(*n), last(c + buffer_size()), node(n) {}
        // iterator -> const_iterator 隐式转换
        template <class P2, class R2, class = enable_if_t<is_convertible<P2, Ptr>::value>>
        iterator_impl(const iterator_impl<P2, R2>& o)
            : cur(o.cur), first(o.first), last(o.last), node(o.node) {}

        void set_node(map_pointer new_node) noexcept {
            node = new_node;
            first = *new_node;
            last = first + static_cast<difference_type>(buffer_size());
        }

        reference operator*() const { return *cur; }
        pointer operator->() const { return cur; }
        iterator_impl& operator++() {
            ++cur;
            if (cur == last) { set_node(node + 1); cur = first; }
            return *this;
        }
        iterator_impl operator++(int) { auto t = *this; ++*this; return t; }
        iterator_impl& operator--() {
            if (cur == first) { set_node(node - 1); cur = last; }
            --cur;
            return *this;
        }
        iterator_impl operator--(int) { auto t = *this; --*this; return t; }
        iterator_impl& operator+=(difference_type n) {
            const difference_type buf = static_cast<difference_type>(buffer_size());
            difference_type offset = n + (cur - first);
            if (offset >= 0 && offset < buf) {
                cur += n;
            } else {
                difference_type node_offset =
                    offset > 0 ? offset / buf : -((-offset - 1) / buf) - 1;
                set_node(node + node_offset);
                cur = first + (offset - node_offset * buf);
            }
            return *this;
        }
        iterator_impl& operator-=(difference_type n) { return *this += -n; }
        iterator_impl operator+(difference_type n) const { auto t = *this; return t += n; }
        iterator_impl operator-(difference_type n) const { auto t = *this; return t -= n; }
        reference operator[](difference_type n) const { return *(*this + n); }
        template <class P2, class R2>
        difference_type operator-(const iterator_impl<P2, R2>& o) const {
            return static_cast<difference_type>(buffer_size()) * (node - o.node - 1) + (cur - first) + (o.last - o.cur);
        }

        template <class P2, class R2>
        bool operator==(const iterator_impl<P2, R2>& o) const { return cur == o.cur; }
        template <class P2, class R2>
        bool operator!=(const iterator_impl<P2, R2>& o) const { return cur != o.cur; }
        template <class P2, class R2>
        bool operator<(const iterator_impl<P2, R2>& o) const {
            return node == o.node ? cur < o.cur : node < o.node;
        }
        template <class P2, class R2>
        bool operator>(const iterator_impl<P2, R2>& o) const { return o < *this; }
        template <class P2, class R2>
        bool operator<=(const iterator_impl<P2, R2>& o) const { return !(o < *this); }
        template <class P2, class R2>
        bool operator>=(const iterator_impl<P2, R2>& o) const { return !(*this < o); }
    };

    using iterator = iterator_impl<T*, T&>;
    using const_iterator = iterator_impl<const T*, const T&>;
    using reverse_iterator = mystl::reverse_iterator<iterator>;
    using const_reverse_iterator = mystl::reverse_iterator<const_iterator>;
private:
    using alloc_traits = allocator_traits<Alloc>;
    using map_pointer = T**;
    using map_alloc = typename alloc_traits::template rebind_alloc<T*>;
    using map_traits = allocator_traits<map_alloc>;
    map_pointer map_ = nullptr;
    size_type map_size_ = 0;
    // 指向首元素
    iterator start_;
    // 指向尾后元素
    iterator finish_;
    Alloc alloc_;
    pointer allocate_node() { return alloc_traits::allocate(alloc_, buffer_size()); }
    void deallocate_node(pointer p) noexcept {
        alloc_traits::deallocate(alloc_, p, buffer_size());
    }
    map_pointer allocate_map(size_type n) {
        map_alloc ma(alloc_);
        return map_traits::allocate(ma, n);
    }
    void deallocate_map(map_pointer p, size_type n) noexcept {
        map_alloc ma(alloc_);
        map_traits::deallocate(ma, p, n);
    }

    // 保证容器含num_elems个未初始化的元素
    void initialize_map(size_type num_elems) {
        size_type num_nodes = num_elems / buffer_size() + 1;
        map_size_ = num_nodes + 2 < 8 ? 8 : num_nodes + 2;
        map_ = allocate_map(map_size_);
        map_pointer nstart = map_ + (map_size_ - num_nodes) / 2;
        map_pointer nfinish = nstart + num_nodes;
        map_pointer p = nstart;
        try {
            for (; p < nfinish; ++p) *p = allocate_node();
        } catch (...) {
            for (map_pointer q = nstart; q < p; ++q) deallocate_node(*q);
            deallocate_map(map_, map_size_);
            map_ = nullptr;
            throw;
        }
        start_.set_node(nstart);
        start_.cur = start_.first;
        finish_.set_node(nfinish - 1);
        finish_.cur = finish_.first + static_cast<difference_type>(num_elems % buffer_size());
    }

    void destroy_elements() noexcept {
        if (start_.node == finish_.node) {
            detail::destroy_a(alloc_, start_.cur, finish_.cur);
        } else {
            detail::destroy_a(alloc_, start_.cur, start_.last);
            for (map_pointer p = start_.node + 1; p < finish_.node; ++p)
                detail::destroy_a(alloc_, *p, *p + buffer_size());
            detail::destroy_a(alloc_, finish_.first, finish_.cur);
        }
    }

    void free_all() noexcept {
        if (!map_) return;
        destroy_elements();
        for (map_pointer p = start_.node; p <= finish_.node; ++p) deallocate_node(*p);
        deallocate_map(map_, map_size_);
        map_ = nullptr;
        map_size_ = 0;
    }

    // 把finish所在块剔除，尾部至少有nodes_to_add个块可用
    void reserve_map_at_back(size_type nodes_to_add = 1) {
        if (nodes_to_add + 1 > map_size_ - static_cast<size_type>(finish_.node - map_))
            reallocate_map(nodes_to_add, false);
    }
    // 把start所在块剔除，首部至少有nodes_to_add个块可用
    void reserve_map_at_front(size_type nodes_to_add = 1) {
        if (nodes_to_add > static_cast<size_type>(start_.node - map_))
            reallocate_map(nodes_to_add, true);
    }

    void reallocate_map(size_type nodes_to_add, bool add_at_front) {
        // 计入start和finish后所有已占用块
        const size_type old_num_nodes = static_cast<size_type>(finish_.node - start_.node + 1);
        // 至少所需块
        const size_type new_num_nodes = old_num_nodes + nodes_to_add;
        map_pointer new_start;
        // 现有块足够
        if (map_size_ > 2 * new_num_nodes) {
            // 确定新的start块（原则：保持需求侧多nodes_to_add个块）
            new_start = map_ + (map_size_ - new_num_nodes) / 2 + (add_at_front ? nodes_to_add : 0);
            // 向前方转移
            if (new_start < start_.node) {
                mystl::copy(start_.node, finish_.node + 1, new_start);
            }
            // 向后方转移
            else {
                mystl::copy_backward(start_.node, finish_.node + 1, new_start + old_num_nodes);
            }
        } else {
            // 扩展
            size_type new_map_size = map_size_ + mystl::max(map_size_, nodes_to_add) + 2;
            map_pointer new_map = allocate_map(new_map_size);
            // 确定新的start块（原则：保持需求侧多nodes_to_add个块）
            new_start = new_map + (new_map_size - new_num_nodes) / 2 + (add_at_front ? nodes_to_add : 0);
            // 转移
            mystl::copy(start_.node, finish_.node + 1, new_start);
            // 释放
            deallocate_map(map_, map_size_);
            map_ = new_map;
            map_size_ = new_map_size;
        }
        // 更新
        start_.set_node(new_start);
        finish_.set_node(new_start + old_num_nodes - 1);
    }

    // 让[first,last)区间元素逐个插入
    template <class InputIt>
    void range_init(InputIt first, InputIt last, input_iterator_tag) {
        initialize_map(0);
        for (; first != last; ++first) push_back(*first);
    }

    template <class ForwardIt>
    void range_init(ForwardIt first, ForwardIt last, forward_iterator_tag) {
        size_type n = static_cast<size_type>(mystl::distance(first, last));
        // 先保证容器含n个容纳元素的合法区间
        initialize_map(n);
        // 按[first,last)区域内元素来逐个构造从start_开始的每个元素
        detail::uninitialized_copy_a(alloc_, first, last, start_);
    }

public:
    // -------------------------------------------------------------- 构造/析构
    deque() : deque(Alloc()) {}
    explicit deque(const Alloc& a) : alloc_(a) { initialize_map(0); }
    explicit deque(size_type n, const Alloc& a = Alloc()) : alloc_(a) {
        initialize_map(n);
        // 对[start_, finish_)区间内每个元素用T()进行拷贝构造
        detail::uninitialized_fill_a(alloc_, start_, finish_, T());
    }

    deque(size_type n, const T& value, const Alloc& a = Alloc()) : alloc_(a) {
        initialize_map(n);
        // 对[start_, finish_)区间内每个元素用value进行拷贝构造
        detail::uninitialized_fill_a(alloc_, start_, finish_, value);
    }

    // 让容器初始恰好由[first,last)元素来构造
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    deque(InputIt first, InputIt last, const Alloc& a = Alloc()) : alloc_(a) {
        range_init(first, last, typename iterator_traits<InputIt>::iterator_category());
    }

    deque(const deque& other) : alloc_(other.alloc_) {
        initialize_map(other.size());
        detail::uninitialized_copy_a(alloc_, other.start_, other.finish_, start_);
    }

    deque(deque&& other) noexcept
        : map_(other.map_), map_size_(other.map_size_),
          start_(other.start_), finish_(other.finish_),
          alloc_(mystl::move(other.alloc_)) {
        other.map_ = nullptr;
        other.map_size_ = 0;
        other.start_ = iterator();
        other.finish_ = iterator();
    }

    // 让容器初始恰好由[il.begin(), il.end())元素来构造
    deque(std::initializer_list<T> il, const Alloc& a = Alloc()) : alloc_(a) {
        range_init(il.begin(), il.end(), random_access_iterator_tag());
    }

    ~deque() { free_all(); }
    // ------------------------------------------------------------------ 赋值
    deque& operator=(const deque& other) {
        if (this != &other) {
            deque tmp(other);
            swap(tmp);
        }
        return *this;
    }

    deque& operator=(deque&& other) noexcept {
        if (this != &other) {
            free_all();
            alloc_ = mystl::move(other.alloc_);
            map_ = other.map_;
            map_size_ = other.map_size_;
            start_ = other.start_;
            finish_ = other.finish_;
            other.map_ = nullptr;
            other.map_size_ = 0;
            other.start_ = iterator();
            other.finish_ = iterator();
        }
        return *this;
    }

    deque& operator=(std::initializer_list<T> il) {
        deque tmp(il, alloc_);
        swap(tmp);
        return *this;
    }

    allocator_type get_allocator() const { return alloc_; }
    // ---------------------------------------------------------------- 迭代器
    iterator begin() noexcept { return start_; }
    const_iterator begin() const noexcept { return start_; }
    const_iterator cbegin() const noexcept { return start_; }
    iterator end() noexcept { return finish_; }
    const_iterator end() const noexcept { return finish_; }
    const_iterator cend() const noexcept { return finish_; }
    reverse_iterator rbegin() noexcept { return reverse_iterator(finish_); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(finish_); }
    reverse_iterator rend() noexcept { return reverse_iterator(start_); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(start_); }
    // ------------------------------------------------------------------ 容量
    bool empty() const noexcept { return start_ == finish_; }
    size_type size() const noexcept { return static_cast<size_type>(finish_ - start_); }
    void resize(size_type n) {
        // 现有元素过量时，不断取出尾元素直到符合要求
        while (size() > n) pop_back();
        // 现有元素不足时，不断尾部插入默认构造元素直到符合要求
        while (size() < n) emplace_back();
    }

    void resize(size_type n, const T& value) {
        while (size() > n) pop_back();
        while (size() < n) push_back(value);
    }

    void shrink_to_fit() noexcept {}  // 非必须；保持接口兼容的空实现
    // -------------------------------------------------------------- 元素访问
    reference operator[](size_type i) { return start_[static_cast<difference_type>(i)]; }
    const_reference operator[](size_type i) const {
        return start_[static_cast<difference_type>(i)];
    }

    reference at(size_type i) {
        if (i >= size()) throw std::out_of_range("mystl::deque::at");
        return (*this)[i];
    }
    const_reference at(size_type i) const {
        if (i >= size()) throw std::out_of_range("mystl::deque::at");
        return (*this)[i];
    }

    // 首元素
    reference front() { return *start_; }
    const_reference front() const { return *start_; }
    // 尾元素
    reference back() { return *(finish_ - 1); }
    const_reference back() const { return *(finish_ - 1); }
    // ------------------------------------------------------------------ 修改
    template <class... Args>
    reference emplace_back(Args&&... args) {
        T* slot;  // 直接记住构造槽位，避免返回 back() 时的迭代器除法
        if (finish_.cur != finish_.last - 1) {
            slot = finish_.cur;
            alloc_traits::construct(alloc_, slot, mystl::forward<Args>(args)...);
            ++finish_.cur;
        } else {
            // 先保证finish之后至少有一个空块
            reserve_map_at_back();
            *(finish_.node + 1) = allocate_node();
            slot = finish_.cur;
            try {
                // 先在当前 chunk 的最后一个槽位构造，再滚动 finish_。
                alloc_traits::construct(alloc_, slot, mystl::forward<Args>(args)...);
            } catch (...) {
                deallocate_node(*(finish_.node + 1));
                throw;
            }
            finish_.set_node(finish_.node + 1);
            // finish_.cur指向尾后元素保持不变式成立：
            // finish_.cur必然指向某个块内从首元素~尾元素内的每个元素
            finish_.cur = finish_.first;
        }
        return *slot;
    }

    template <class... Args>
    reference emplace_front(Args&&... args) {
        T* slot;
        if (start_.cur != start_.first) {
            slot = start_.cur - 1;
            alloc_traits::construct(alloc_, slot, mystl::forward<Args>(args)...);
            --start_.cur;
        } else {
            // 保证start之前至少有一个空块
            reserve_map_at_front();
            *(start_.node - 1) = allocate_node();
            slot = *(start_.node - 1) + buffer_size() - 1;
            try {
                alloc_traits::construct(alloc_, slot, mystl::forward<Args>(args)...);
            } catch (...) {
                deallocate_node(*(start_.node - 1));
                throw;
            }
            start_.set_node(start_.node - 1);
            // 指向新块尾元素
            start_.cur = start_.last - 1;
        }
        return *slot;
    }

    // 尾部插入元素
    void push_back(const T& v) { emplace_back(v); }
    void push_back(T&& v) { emplace_back(mystl::move(v)); }
    // 首部插入元素
    void push_front(const T& v) { emplace_front(v); }
    void push_front(T&& v) { emplace_front(mystl::move(v)); }
    // 移除尾元素
    void pop_back() {
        if (finish_.cur != finish_.first) {
            --finish_.cur;
            alloc_traits::destroy(alloc_, finish_.cur);
        } else {
            // 当前 chunk 已空：尾元素在上一个 chunk 的末尾。
            map_pointer prev_node = finish_.node - 1;
            alloc_traits::destroy(alloc_, *prev_node + buffer_size() - 1);
            deallocate_node(finish_.first);
            finish_.set_node(prev_node);
            finish_.cur = finish_.last - 1;
        }
    }

    // 移除首元素
    void pop_front() {
        alloc_traits::destroy(alloc_, start_.cur);
        ++start_.cur;
        if (start_.cur == start_.last && start_.node != finish_.node) {
            deallocate_node(start_.first);
            start_.set_node(start_.node + 1);
            start_.cur = start_.first;
        }
    }
    // 中间位置插入
    iterator insert(const_iterator pos, const T& value) { return emplace(pos, value); }
    iterator insert(const_iterator pos, T&& value) {
        return emplace(pos, mystl::move(value));
    }

    // 以构造方式在目标位置插入新元素，返回新的目标位置迭代器
    template <class... Args>
    iterator emplace(const_iterator pos, Args&&... args) {
        const difference_type idx = pos - start_;
        // 目标位置就是首部，首部插入
        if (idx == 0) {
            emplace_front(mystl::forward<Args>(args)...);
            return start_;
        }
        // 目标位置位于尾后，尾部插入
        if (idx == static_cast<difference_type>(size())) {
            emplace_back(mystl::forward<Args>(args)...);
            return finish_ - 1;
        }
        // 构造值
        T value(mystl::forward<Args>(args)...);
        // 落在前半段
        if (idx < static_cast<difference_type>(size() / 2)) {
            // 先在首部插入一个值
            push_front(mystl::move(front()));
            iterator b = start_;
            // 把目标之前剩余元素逐个转移到前一个位置
            mystl::move(b + 2, b + idx + 1, b + 1);
            // 对空出的目标位置进行设置
            *(b + idx) = mystl::move(value);
            return b + idx;
        } else {
            // 先在尾后插入一个值
            push_back(mystl::move(back()));
            iterator b = start_;
            const difference_type n = static_cast<difference_type>(size());
            // 从目标位置开始逐个后移一位
            mystl::move_backward(b + idx, b + n - 1, b + n);
            // 空出的目标位置进行设置
            *(b + idx) = mystl::move(value);
            return b + idx;
        }
    }

    // 移除目标位置元素，返回新的目标位置迭代器
    iterator erase(const_iterator pos) {
        // 目标索引
        const difference_type idx = pos - start_;
        if (idx == 0) {
            // 移除首元素
            pop_front();
            return start_;
        }
        if (idx == static_cast<difference_type>(size()) - 1) {
            // 移除尾元素
            pop_back();
            // 此时返回的迭代器指向尾后位置
            return finish_;
        }
        // 落在前半部
        if (idx < static_cast<difference_type>(size() / 2)) {
            iterator p = start_ + idx;
            // 对落在目标位置之前各个元素从后向前逐个向前转移
            mystl::move_backward(start_, p, p + 1);
            // 移除首元素
            pop_front();
            return start_ + idx;
        } 
        // 落在后半部
        else {
            iterator p = start_ + idx;
            // 对目标元素后续各个元素逐个向前转移
            mystl::move(p + 1, finish_, p);
            // 移除尾元素
            pop_back();
            return start_ + idx;
        }
    }

    // 移除[first, last)区间内所有元素，返回代表目标位置的迭代器
    iterator erase(const_iterator first, const_iterator last) {
        // 之前区域元素数
        const difference_type fi = first - start_;
        // 移除元素数
        const difference_type n = last - first;
        if (n == 0) return start_ + fi;
        // 全部移除
        if (first == start_ && last == finish_) {
            clear();
            return finish_;
        }
        const difference_type len = static_cast<difference_type>(size());
        // 剔除移除区域后，前面元素少于后面
        if (fi < (len - n) / 2) {
            // 前面元素从后向前逐个转移到新位置
            mystl::move_backward(start_, start_ + fi, start_ + fi + n);
            // 前面n个移除
            for (difference_type i = 0; i < n; ++i) pop_front();
        } else {
            // 后面元素逐个转移到前面
            mystl::move(start_ + fi + n, finish_, start_ + fi);
            for (difference_type i = 0; i < n; ++i) pop_back();
        }
        // 新的目标位置迭代器
        return start_ + fi;
    }

    void clear() noexcept {
        // 中间
        for (map_pointer node = start_.node + 1; node < finish_.node; ++node) {
            // 块内析构
            detail::destroy_a(alloc_, *node, *node + buffer_size());
            // 块释放
            deallocate_node(*node);
        }
        if (start_.node != finish_.node) {
            // 首块块内元素析构
            detail::destroy_a(alloc_, start_.cur, start_.last);
            // 末块块内元素析构
            detail::destroy_a(alloc_, finish_.first, finish_.cur);
            // 尾块释放
            deallocate_node(finish_.first);
        } else {
            // 块内元素析构
            detail::destroy_a(alloc_, start_.cur, finish_.cur);
        }
        // 保留一个块，无元素
        finish_ = start_;
    }

    void swap(deque& other) noexcept {
        mystl::swap(map_, other.map_);
        mystl::swap(map_size_, other.map_size_);
        swap_iter(start_, other.start_);
        swap_iter(finish_, other.finish_);
        mystl::swap(alloc_, other.alloc_);
    }

private:
    static void swap_iter(iterator& a, iterator& b) noexcept {
        mystl::swap(a.cur, b.cur);
        mystl::swap(a.first, b.first);
        mystl::swap(a.last, b.last);
        mystl::swap(a.node, b.node);
    }
};

// ------------------------------------------------------------- 关系运算符
template <class T, class Alloc>
bool operator==(const deque<T, Alloc>& a, const deque<T, Alloc>& b) {
    return a.size() == b.size() && mystl::equal(a.begin(), a.end(), b.begin());
}
template <class T, class Alloc>
bool operator!=(const deque<T, Alloc>& a, const deque<T, Alloc>& b) { return !(a == b); }
template <class T, class Alloc>
bool operator<(const deque<T, Alloc>& a, const deque<T, Alloc>& b) {
    return mystl::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
}
template <class T, class Alloc>
bool operator>(const deque<T, Alloc>& a, const deque<T, Alloc>& b) { return b < a; }
template <class T, class Alloc>
bool operator<=(const deque<T, Alloc>& a, const deque<T, Alloc>& b) { return !(b < a); }
template <class T, class Alloc>
bool operator>=(const deque<T, Alloc>& a, const deque<T, Alloc>& b) { return !(a < b); }
template <class T, class Alloc>
void swap(deque<T, Alloc>& a, deque<T, Alloc>& b) noexcept { a.swap(b); }

}  // namespace mystl

// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// vector：动态数组。
// - 增长策略：容量不足时按 max(2x, 需求) 扩容；
// - 扩容迁移使用 uninitialized_move_if_noexcept，保证强异常安全；
// - 迭代器为原生指针（随机访问）；
// - 分配器通过模板参数注入，所有堆内存均经由 allocator_traits。
#include <cstddef>
#include <initializer_list>
#include <stdexcept>

#include "../core/algorithm.hpp"
#include "../core/allocator.hpp"
#include "../core/functional.hpp"
#include "../core/iterator.hpp"
#include "../core/type_traits.hpp"
#include "../core/uninitialized.hpp"
#include "../core/utility.hpp"

namespace mystl {

// 容量分配和扩容默认使用内置分配器（原始内存分配/释放用malloc/free，对象构造/析构分别执行构造函数/析构函数）
template <class T, class Alloc = allocator<T>>
class vector {
public:
    using value_type = T;
    using allocator_type = Alloc;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;
    using reverse_iterator = mystl::reverse_iterator<iterator>;
    using const_reverse_iterator = mystl::reverse_iterator<const_iterator>;
private:
    // 分配器特性萃取
    using alloc_traits = allocator_traits<Alloc>;
    // 首元素指针
    pointer start_ = nullptr;
    // 尾后元素指针
    pointer finish_ = nullptr;
    // 内存区域尾后位置
    pointer end_of_storage_ = nullptr;
    // 分配器，利用分配器完成T类型对象的原始内存分配/释放，对象构造/对象析构
    Alloc alloc_;
    // 现有容量不满足要求，若放大2倍可满足，采用放大2倍值；否则，直接按要求的来
    size_type grow_for(size_type required) const {
        size_type cap = capacity();
        size_type doubled = cap == 0 ? 1 : cap * 2;
        return doubled < required ? required : doubled;
    }
    // 分配一块容量为new_cap区域，完成元素转移
    void reallocate_to(size_type new_cap) {
        pointer ns = alloc_traits::allocate(alloc_, new_cap);
        pointer nf = ns;
        try {
            // T拥有不抛异常移动构造采用移动构造；否则采用拷贝构造
            nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_, finish_, ns);
        } catch (...) {
            // 过程抛异常，已转移部分需逐个元素析构
            detail::destroy_a(alloc_, ns, nf);
            // 新区域释放
            alloc_traits::deallocate(alloc_, ns, new_cap);
            throw;
        }
        // 元素区域内元素析构
        detail::destroy_a(alloc_, start_, finish_);
        // 原始区域内存释放
        if (start_) alloc_traits::deallocate(alloc_, start_, capacity());
        start_ = ns;
        finish_ = nf;
        end_of_storage_ = ns + new_cap;
    }
    // 所有已有元素析构+现有内存区域释放
    void free_all() noexcept {
        detail::destroy_a(alloc_, start_, finish_);
        if (start_) alloc_traits::deallocate(alloc_, start_, capacity());
        start_ = finish_ = end_of_storage_ = nullptr;
    }
    // 把[first,last)区间内每个元素依次加入容器尾部
    template <class InputIt>
    void range_init(InputIt first, InputIt last, input_iterator_tag) {
        for (; first != last; ++first) push_back(*first);
    }
    // 按[first, last)分配恰可容纳这个数量元素的内存区域+按[first,last)内每个元素设置容器内每个元素
    template <class ForwardIt>
    void range_init(ForwardIt first, ForwardIt last, forward_iterator_tag) {
        size_type n = static_cast<size_type>(mystl::distance(first, last));
        if (n == 0) return;
        start_ = alloc_traits::allocate(alloc_, n);
        try {
            finish_ = detail::uninitialized_copy_a(alloc_, first, last, start_);
        } catch (...) {
            alloc_traits::deallocate(alloc_, start_, n);
            start_ = nullptr;
            throw;
        }
        end_of_storage_ = start_ + n;
    }
    template <class InputIt>
    iterator insert_range(const_iterator pos, InputIt first, InputIt last, input_iterator_tag) {
        // 把[first,last)逐个添加到临时容器
        vector tmp(alloc_);
        for (; first != last; ++first) tmp.push_back(*first);
        // 转移临时容器到以pos为起始位置区域
        return insert_range(pos, make_move_iterator(tmp.begin()), make_move_iterator(tmp.end()), random_access_iterator_tag());
    }
    // 把[first, last)区域所有元素插入pos开始区域，插入后[first,last)区域内元素依然有效
    template <class ForwardIt>
    iterator insert_range(const_iterator pos, ForwardIt first, ForwardIt last, forward_iterator_tag) {
        // 目标位置索引
        const size_type idx = static_cast<size_type>(pos - start_);
        // 待插入区域元素数
        const size_type n = static_cast<size_type>(mystl::distance(first, last));
        if (n == 0) return start_ + idx;
        // 0 1 2 3 ^ ^ ^ |
        // 容器剩余空间
        if (static_cast<size_type>(end_of_storage_ - finish_) >= n) {
            // 从目标位置开始到尾部的元素数，将这部分称为后半段
            const size_type elems_after = size() - idx;
            pointer old_finish = finish_;
            // 容器内[first, last)是有效元素区域，[last,end_of_sto)是未初始化区域
            // 后半段数量大于n
            if (elems_after > n) {
                // 先把最后n个元素转移到正确位置--正向转移，不用担心元素覆盖（最高效的转移）
                detail::uninitialized_move_a(alloc_, finish_ - n, finish_, finish_);
                finish_ += n;
                // 后半段剩余元素也转移到正确位置--不能使用正向转移，因为可能产生元素覆盖，而后向则不会（保持正确下最优的选择）
                mystl::move_backward(start_ + idx, old_finish - n, old_finish);
                // 正向拷贝--（正向效率最优，拷贝是插入后[first, last)原始区域内元素依然保持有效）
                mystl::copy(first, last, start_ + idx);
            } 
            else {
                // 此时待插入区域元素数量大于等于后半段
                ForwardIt mid = first;
                mystl::advance(mid, static_cast<difference_type>(elems_after));
                // 直接把插入区域多出元素放到正确位置
                finish_ = detail::uninitialized_copy_a(alloc_, mid, last, finish_);
                // 批量正向转移（效率最高，此时不担心出现元素重叠）
                detail::uninitialized_move_a(alloc_, start_ + idx, old_finish, finish_);
                finish_ += elems_after;
                // 把待插入区域前面剩余元素放到正确位置
                mystl::copy(first, mid, start_ + idx);
            }
        } 
        else {
            // 新的容量必须可以容纳所有元素
            const size_type new_cap = grow_for(size() + n);
            // 原始内存区域
            pointer ns = alloc_traits::allocate(alloc_, new_cap);
            pointer nf = ns;
            try {
                // 把前半部批量转移到新区域
                nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_, start_ + idx, ns);
                // 把插入区域批量拷贝到正确位置
                nf = detail::uninitialized_copy_a(alloc_, first, last, nf);
                // 把后半段批量转移到新区域
                nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_ + idx, finish_, nf);
            } catch (...) {
                // 转移过程产生异常
                // 已构造元素需析构
                detail::destroy_a(alloc_, ns, nf);
                // 释放新区域
                alloc_traits::deallocate(alloc_, ns, new_cap);
                throw;
            }
            // 析构（无论是拷贝还是移动转移，对转移操作后元素执行析构总是正确的）
            detail::destroy_a(alloc_, start_, finish_);
            // 内存释放
            if (start_) alloc_traits::deallocate(alloc_, start_, capacity());
            // 更新
            start_ = ns;
            finish_ = nf;
            end_of_storage_ = ns + new_cap;
        }
        return start_ + idx;
    }
public:
    // -------------------------------------------------------------- 构造/析构
    // 默认构造下采用内置分配器+初始为空
    vector() : vector(Alloc()) {}
    explicit vector(const Alloc& a) noexcept : alloc_(a) {}
    // 初始时包含已分配内存区域，含n个默认构造的有效元素
    explicit vector(size_type n, const Alloc& a = Alloc()) : alloc_(a) {
        if (n == 0) return;
        start_ = alloc_traits::allocate(alloc_, n);
        try {
            finish_ = detail::uninitialized_fill_n_a(alloc_, start_, n, T());
        } catch (...) {
            // 异常下，已分配区域释放
            alloc_traits::deallocate(alloc_, start_, n);
            start_ = nullptr;
            throw;
        }
        end_of_storage_ = start_ + n;
    }
    // 初始时包含已分配内存区域，含n个按value拷贝构造的有效元素
    vector(size_type n, const T& value, const Alloc& a = Alloc()) : alloc_(a) {
        if (n == 0) return;
        start_ = alloc_traits::allocate(alloc_, n);
        try {
            finish_ = detail::uninitialized_fill_n_a(alloc_, start_, n, value);
        } catch (...) {
            alloc_traits::deallocate(alloc_, start_, n);
            start_ = nullptr;
            throw;
        }
        end_of_storage_ = start_ + n;
    }
    // 只有InputIt下值类型不是整形，enable_if_t<!is_integral<InputIt>::value>才是编译合法的语句，才能出现在候选模板
    // 初始时包含已分配内存区域，含[first,last)区间内所有元素
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    vector(InputIt first, InputIt last, const Alloc& a = Alloc()) : alloc_(a) {
        range_init(first, last, typename iterator_traits<InputIt>::iterator_category());
    }
    // 初始时包含已分配内存区域，含[first, last)区间内所有元素
    vector(const vector& other) : alloc_(other.alloc_) {
        range_init(other.begin(), other.end(), random_access_iterator_tag());
    }
    // 初始时包含已分配内存区域，含[first, last)区间内所有元素
    vector(const vector& other, const Alloc& a) : alloc_(a) {
        range_init(other.begin(), other.end(), random_access_iterator_tag());
    }
    // 采用转移（转移会把被转移对象掏空）
    vector(vector&& other) noexcept
        : start_(other.start_), finish_(other.finish_),
          end_of_storage_(other.end_of_storage_), alloc_(mystl::move(other.alloc_)) {
        other.start_ = other.finish_ = other.end_of_storage_ = nullptr;
    }
    // 采用转移
    vector(vector&& other, const Alloc& a) : alloc_(a) {
        if (a == other.alloc_) {
            start_ = other.start_;
            finish_ = other.finish_;
            end_of_storage_ = other.end_of_storage_;
            other.start_ = other.finish_ = other.end_of_storage_ = nullptr;
        } else {
            range_init(make_move_iterator(other.begin()), make_move_iterator(other.end()), random_access_iterator_tag());
        }
    }
    // 初始时包含已分配内存区域，含[first, last)区间内所有元素
    vector(std::initializer_list<T> il, const Alloc& a = Alloc()) : alloc_(a) {
        range_init(il.begin(), il.end(), random_access_iterator_tag());
    }
    // 释放
    ~vector() { free_all(); }
    // ------------------------------------------------------------------ 赋值
    // 赋值操作符
    vector& operator=(const vector& other) {
        if (this != &other) {
            // 拷贝构造
            vector tmp(other);
            swap(tmp);
        }
        return *this;
    }
    // 移动赋值操作符
    vector& operator=(vector&& other) noexcept {
        if (this != &other) {
            free_all();
            alloc_ = mystl::move(other.alloc_);
            start_ = other.start_;
            finish_ = other.finish_;
            end_of_storage_ = other.end_of_storage_;
            other.start_ = other.finish_ = other.end_of_storage_ = nullptr;
        }
        return *this;
    }
    // 赋值操作符重载
    vector& operator=(std::initializer_list<T> il) {
        assign(il.begin(), il.end());
        return *this;
    }
    // 让容器恰好含n个值为value的元素
    void assign(size_type n, const T& value) {
        // n超出现有容量
        if (n > capacity()) {
            // 临时构造一个含n个值为value元素容器
            vector tmp(n, value, alloc_);
            // 交换
            swap(tmp);
        } 
        // n超出现有元素但不超过容量
        else if (n > size()) {
            // 现有元素设置为value
            mystl::fill(start_, finish_, value);
            // 剩余未初始化部分按value构造
            finish_ = detail::uninitialized_fill_n_a(alloc_, finish_, n - size(), value);
        } 
        // n小于等于现有元素
        else {
            // 设置前n个元素为value
            pointer e = mystl::fill_n(start_, static_cast<difference_type>(n), value);
            // 多出元素析构掉            
            detail::destroy_a(alloc_, e, finish_);
            finish_ = e;
        }
    }
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    void assign(InputIt first, InputIt last) {
        // 临时构造一个容器含指定数量预期元素
        vector tmp(first, last, alloc_);
        // 交换（泛型算法）
        swap(tmp);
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
    const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(finish_); }
    reverse_iterator rend() noexcept { return reverse_iterator(start_); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(start_); }
    const_reverse_iterator crend() const noexcept { return const_reverse_iterator(start_); }
    // ------------------------------------------------------------------ 容量
    bool empty() const noexcept { return start_ == finish_; }
    size_type size() const noexcept { return static_cast<size_type>(finish_ - start_); }
    size_type capacity() const noexcept { return static_cast<size_type>(end_of_storage_ - start_); }
    // 理论极限元素数
    size_type max_size() const noexcept { return alloc_traits::max_size(alloc_) / 2; }
    // 保证容器足以现有内存足以容纳n个元素
    void reserve(size_type n) {
        if (n > capacity()) reallocate_to(n);
    }
    // 让容器容纳恰好可容纳现有元素
    void shrink_to_fit() {
        // 无法收缩
        if (finish_ == end_of_storage_) return;
        // 收缩后成为空集
        if (empty()) { free_all(); return; }
        // 按恰好可容纳现有元素去分配新区域并转移和释放
        reallocate_to(size());
    }
    // 改变容器有效元素数
    void resize(size_type n) {
        // 有效元素变少
        if (n < size()) {
            // 超出部分析构
            pointer e = start_ + n;
            detail::destroy_a(alloc_, e, finish_);
            finish_ = e;
        } 
        // 有效元素增加
        else if (n > size()) {
            // 先保证有容纳这些元素的空间
            reserve(n);
            // 对多出元素按默认构造去构造
            finish_ = detail::uninitialized_fill_n_a(alloc_, finish_, n - size(), T());
        }
    }
    // 改变容器有效元素数
    void resize(size_type n, const T& value) {
        // 有效元素减少
        if (n < size()) {
            // 超出部分析构
            pointer e = start_ + n;
            detail::destroy_a(alloc_, e, finish_);
            finish_ = e;
        } 
        // 有效元素增加
        else if (n > size()) {
            // 超出容量限制
            if (n > capacity()) {
                // 临时容器
                vector tmp(alloc_);
                // 分配足以容纳所需元素的空间
                tmp.reserve(n);
                // 批量转移
                tmp.finish_ = detail::uninitialized_move_if_noexcept_a(tmp.alloc_, start_, finish_, tmp.start_);
                // 多出元素按指定值设置
                tmp.finish_ = detail::uninitialized_fill_n_a(tmp.alloc_, tmp.finish_, n - size(), value);
                // 交换（释放现有，采纳临时）
                swap(tmp);
            } else {
                // 多出元素按指定值构造
                finish_ = detail::uninitialized_fill_n_a(alloc_, finish_, n - size(), value);
            }
        }
    }
    // -------------------------------------------------------------- 元素访问
    // 随即访问操作符
    reference operator[](size_type i) { return start_[i]; }
    const_reference operator[](size_type i) const { return start_[i]; }
    // 随即访问+索引合法性检测
    reference at(size_type i) {
        if (i >= size()) throw std::out_of_range("mystl::vector::at");
        return start_[i];
    }
    const_reference at(size_type i) const {
        if (i >= size()) throw std::out_of_range("mystl::vector::at");
        return start_[i];
    }
    // 首元素引用
    reference front() { return *start_; }
    const_reference front() const { return *start_; }
    // 尾元素引用
    reference back() { return *(finish_ - 1); }
    const_reference back() const { return *(finish_ - 1); }
    // 数据区域起始地址
    pointer data() noexcept { return start_; }
    const_pointer data() const noexcept { return start_; }
    // ------------------------------------------------------------------ 修改
    // 以拷贝构造在尾部添加新元素
    void push_back(const T& value) { emplace_back(value); }
    // 以移动构造在尾部添加新元素
    void push_back(T&& value) { emplace_back(mystl::move(value)); }
    template <class... Args>
    reference emplace_back(Args&&... args) {
        // 容量不足时，先扩容
        if (finish_ == end_of_storage_) reallocate_to(grow_for(size() + 1));
        // 直接在尾后位置执行构造
        alloc_traits::construct(alloc_, finish_, mystl::forward<Args>(args)...);
        // 尾后位置更新
        ++finish_;
        return back();
    }
    // 移除尾部元素
    void pop_back() {
        --finish_;
        // 尾部元素析构
        alloc_traits::destroy(alloc_, finish_);
    }
    // 在指定位置采用构造方式插入新元素
    template <class... Args>
    iterator emplace(const_iterator pos, Args&&... args) {
        // 位置索引
        const size_type idx = static_cast<size_type>(pos - start_);
        // 容量足够
        if (finish_ != end_of_storage_) {
            // 直接在尾后位置构造
            if (idx == size()) {
                alloc_traits::construct(alloc_, finish_, mystl::forward<Args>(args)...);
                // 尾后位置更新
                ++finish_;
            } else {
                // 先在尾后位置从尾部移动元素
                alloc_traits::construct(alloc_, finish_, mystl::move(*(finish_ - 1)));
                // 更新尾后
                ++finish_;
                // 把目标位置之后各个元素依次向后转移（从后向前转移，不用担心覆盖）
                mystl::move_backward(start_ + idx, finish_ - 2, finish_ - 1);
                // 在目标位置构造新元素
                *(start_ + idx) = T(mystl::forward<Args>(args)...);
            }
        } else {
            const size_type new_cap = grow_for(size() + 1);
            // 先分配足以容纳的新区域
            pointer ns = alloc_traits::allocate(alloc_, new_cap);
            pointer nf = ns;
            try {
                // 把前半部转移到新区域
                nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_, start_ + idx, ns);
                // 在目标位置构造新元素（假定新元素构造不会抛出异常）
                alloc_traits::construct(alloc_, nf, mystl::forward<Args>(args)...);
                ++nf;
                // 批量转移后半部
                nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_ + idx, finish_, nf);
            } catch (...) {
                // 异常下已构造的需析构
                detail::destroy_a(alloc_, ns, nf);
                // 新空间释放
                alloc_traits::deallocate(alloc_, ns, new_cap);
                throw;
            }
            // 现有析构和释放
            detail::destroy_a(alloc_, start_, finish_);
            if (start_) alloc_traits::deallocate(alloc_, start_, capacity());
            // 更新
            start_ = ns;
            finish_ = nf;
            end_of_storage_ = ns + new_cap;
        }
        return start_ + idx;
    }
    // 在目标位置以拷贝构造插入新元素
    iterator insert(const_iterator pos, const T& value) { return emplace(pos, value); }
    // 在目标位置以移动构造插入新元素
    iterator insert(const_iterator pos, T&& value) { return emplace(pos, mystl::move(value)); }
    // 在目标位置以拷贝构造插入指定数量指定值
    iterator insert(const_iterator pos, size_type n, const T& value) {
        // 目标位置索引
        const size_type idx = static_cast<size_type>(pos - start_);
        // 新插入元素数
        if (n == 0) return start_ + idx;
        // 0 1 2 3 ^ ^ ^ |
        // 尾部区域足以容纳新元素
        if (static_cast<size_type>(end_of_storage_ - finish_) >= n) {
            T value_copy = value;  // 防止 value 引用容器内元素
            // 后半部元素数
            const size_type elems_after = size() - idx;
            pointer old_finish = finish_;
            // 后半部数量大于新插入
            if (elems_after > n) {
                // 先按插入元素数批量转移尾部元素到正确位置（最高效转移方式）
                detail::uninitialized_move_a(alloc_, finish_ - n, finish_, finish_);
                finish_ += n;
                // 后半部剩余元素逐个转移到正确位置（从后向前，可以避免覆盖）
                mystl::move_backward(start_ + idx, old_finish - n, old_finish);
                // 从插入位置逐个用拷贝构造设置新元素
                mystl::fill(start_ + idx, start_ + idx + n, value_copy);
            } 
            // 0 1 2 3 ^ ^ ^ |
            // 后半部数量小于新插入
            else {
                // 对于新插入中超过后半部的指定元素，从尾后按插入值拷贝构造
                finish_ = detail::uninitialized_fill_n_a(alloc_, finish_, n - elems_after, value_copy);
                // 批量转移后半部元素到正确位置
                detail::uninitialized_move_a(alloc_, start_ + idx, old_finish, finish_);
                finish_ += elems_after;
                // 从目标位置开始按值拷贝逐个设置每个新元素
                mystl::fill(start_ + idx, old_finish, value_copy);
            }
        } 
        // 空间不足
        else {
            // 分配一块容纳够e的新区域
            const size_type new_cap = grow_for(size() + n);
            pointer ns = alloc_traits::allocate(alloc_, new_cap);
            pointer nf = ns;
            try {
                // 前半部转移
                nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_, start_ + idx, ns);
                // 按拷贝构造设置从目标位置开始指定数量新元素
                nf = detail::uninitialized_fill_n_a(alloc_, nf, n, value);
                // 后半部转移
                nf = detail::uninitialized_move_if_noexcept_a(alloc_, start_ + idx, finish_, nf);
            } catch (...) {
                // 异常下，已转移需析构
                detail::destroy_a(alloc_, ns, nf);
                // 新区域释放
                alloc_traits::deallocate(alloc_, ns, new_cap);
                throw;
            }
            // 原始析构和释放
            detail::destroy_a(alloc_, start_, finish_);
            if (start_) alloc_traits::deallocate(alloc_, start_, capacity());
            // 更新
            start_ = ns;
            finish_ = nf;
            end_of_storage_ = ns + new_cap;
        }
        return start_ + idx;
    }
    // 在目标位置插入[first, last)区域内元素
    template <class InputIt, class = enable_if_t<!is_integral<InputIt>::value>>
    iterator insert(const_iterator pos, InputIt first, InputIt last) {
        return insert_range(pos, first, last, typename iterator_traits<InputIt>::iterator_category());
    }
    // 在目标位置插入il区域内元素
    iterator insert(const_iterator pos, std::initializer_list<T> il) {
        return insert(pos, il.begin(), il.end());
    }
    // 移除目标位置元素+返回目标位置新元素迭代器
    iterator erase(const_iterator pos) {
        // 目标位置
        const size_type idx = static_cast<size_type>(pos - start_);
        // 不是尾元素
        if (idx + 1 != size()) {
            // 其后元素依次前移一个位置
            mystl::move(start_ + idx + 1, finish_, start_ + idx);
        }
        // 更新
        --finish_;
        // 尾元素析构
        alloc_traits::destroy(alloc_, finish_);
        // 返回索引处新元素的迭代器
        return start_ + idx;
    }
    // 将[first,last)区域内元素移除+返回起始索引处新元素的迭代器
    iterator erase(const_iterator first, const_iterator last) {
        // 首个移除元素索引
        const size_type fi = static_cast<size_type>(first - start_);
        // 尾后索引
        const size_type li = static_cast<size_type>(last - start_);
        if (first != last) {
            // 移除区域后各个元素逐个转移到正确位置
            pointer e = mystl::move(start_ + li, finish_, start_ + fi);
            // 多余元素析构
            detail::destroy_a(alloc_, e, finish_);
            // 更新
            finish_ = e;
        }
        // 返回起始索引处新元素的迭代器
        return start_ + fi;
    }
    // 清理
    void clear() noexcept {
        // 已有元素析构
        detail::destroy_a(alloc_, start_, finish_);
        // 更新
        finish_ = start_;
    }
    // 泛型交换算法
    void swap(vector& other) noexcept {
        mystl::swap(start_, other.start_);
        mystl::swap(finish_, other.finish_);
        mystl::swap(end_of_storage_, other.end_of_storage_);
        mystl::swap(alloc_, other.alloc_);
    }
};

// ------------------------------------------------------------- 关系运算符
template <class T, class Alloc>
bool operator==(const vector<T, Alloc>& a, const vector<T, Alloc>& b) {
    return a.size() == b.size() && mystl::equal(a.begin(), a.end(), b.begin());
}
template <class T, class Alloc>
bool operator!=(const vector<T, Alloc>& a, const vector<T, Alloc>& b) { return !(a == b); }
template <class T, class Alloc>
bool operator<(const vector<T, Alloc>& a, const vector<T, Alloc>& b) {
    return mystl::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end());
}
template <class T, class Alloc>
bool operator>(const vector<T, Alloc>& a, const vector<T, Alloc>& b) { return b < a; }
template <class T, class Alloc>
bool operator<=(const vector<T, Alloc>& a, const vector<T, Alloc>& b) { return !(b < a); }
template <class T, class Alloc>
bool operator>=(const vector<T, Alloc>& a, const vector<T, Alloc>& b) { return !(a < b); }

// 泛型算法
template <class T, class Alloc>
void swap(vector<T, Alloc>& a, vector<T, Alloc>& b) noexcept { a.swap(b); }

}  // namespace mystl

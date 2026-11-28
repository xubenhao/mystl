// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// multihashmap / multihashset：允许重复键。
// 等值元素在链上保持连续，equal_range 返回完整等价区间；
// erase(key) 删除整个等价区间并返回删除个数。
#include <initializer_list>
#include "../core/pair.hpp"
#include "detail/hashtable.hpp"

namespace mystl {

// ------------------------------------------------------------- multihashmap
template <class Key, class T, class Hash = hash<Key>,
          class KeyEqual = equal_to<Key>, class Alloc = allocator<mystl::pair<const Key, T>>>
class multihashmap {
    struct select1st {
        const Key& operator()(const mystl::pair<const Key, T>& p) const { return p.first; }
    };
    using table_type = detail::hashtable<Key, mystl::pair<const Key, T>, select1st, Hash, KeyEqual, Alloc>;
public:
    using key_type = Key;
    using mapped_type = T;
    using value_type = mystl::pair<const Key, T>;
    using size_type = std::size_t;
    using hasher = Hash;
    using key_equal = KeyEqual;
    using allocator_type = Alloc;
    using iterator = typename table_type::iterator;
    using const_iterator = typename table_type::const_iterator;
    multihashmap() = default;
    explicit multihashmap(size_type bucket_hint, const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {}
    template <class InputIt>
    multihashmap(InputIt first, InputIt last, size_type bucket_hint = 0,
                 const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {
        insert(first, last);
    }
    multihashmap(std::initializer_list<value_type> il, size_type bucket_hint = 0,
                 const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {
        insert(il);
    }

    allocator_type get_allocator() const { return table_.get_allocator(); }
    iterator begin() noexcept { return table_.begin(); }
    const_iterator begin() const noexcept { return table_.begin(); }
    const_iterator cbegin() const noexcept { return table_.cbegin(); }
    iterator end() noexcept { return table_.end(); }
    const_iterator end() const noexcept { return table_.end(); }
    const_iterator cend() const noexcept { return table_.cend(); }

    bool empty() const noexcept { return table_.empty(); }
    size_type size() const noexcept { return table_.size(); }
    // 插入值，返回插入位置迭代器（支持重复键存在，存在时按插入顺序排列）
    iterator insert(const value_type& v) { return table_.insert_multi(v); }
    iterator insert(value_type&& v) { return table_.insert_multi(mystl::move(v)); }
    template <class InputIt>
    void insert(InputIt first, InputIt last) {
        for (; first != last; ++first) table_.insert_multi(*first);
    }
    void insert(std::initializer_list<value_type> il) { insert(il.begin(), il.end()); }
    template <class... Args>
    iterator emplace(Args&&... args) {
        return table_.emplace_multi(mystl::forward<Args>(args)...);
    }
    // 移除指定位置元素，返回更新后此位置迭代器
    iterator erase(const_iterator pos) { return table_.erase(pos); }
    iterator erase(const_iterator first, const_iterator last) { return table_.erase(first, last); }
    // 把键匹配的元素一次性全部移除
    size_type erase(const key_type& k) { return table_.erase_key_multi(k); }
    void clear() noexcept { table_.clear(); }
    void swap(multihashmap& o) noexcept { table_.swap(o.table_); }
    // 首个匹配位置迭代器
    iterator find(const Key& k) { return table_.find(k); }
    const_iterator find(const Key& k) const { return table_.find(k); }
    // 键是否存在
    bool contains(const Key& k) const { return table_.contains(k); }
    // 键对应匹配元素数
    size_type count(const Key& k) const { return table_.count(k); }
    // 返回匹配元素范围
    mystl::pair<iterator, iterator> equal_range(const Key& k) { return table_.equal_range(k); }
    // 桶容量
    size_type bucket_count() const noexcept { return table_.bucket_count(); }
    float load_factor() const noexcept { return table_.load_factor(); }
    float max_load_factor() const noexcept { return table_.max_load_factor(); }
    void max_load_factor(float f) noexcept { table_.max_load_factor(f); }
    void rehash(size_type n) { table_.rehash(n); }
    void reserve(size_type n) { table_.reserve(n); }

private:
    table_type table_;
};

template <class K, class T, class H, class E, class A>
void swap(multihashmap<K, T, H, E, A>& a, multihashmap<K, T, H, E, A>& b) noexcept {
    a.swap(b);
}

// ------------------------------------------------------------- multihashset
template <class Key, class Hash = hash<Key>, class KeyEqual = equal_to<Key>, class Alloc = allocator<Key>>
class multihashset {
    struct identity {
        const Key& operator()(const Key& k) const { return k; }
    };
    using table_type = detail::hashtable<Key, Key, identity, Hash, KeyEqual, Alloc>;

public:
    using key_type = Key;
    using value_type = Key;
    using size_type = std::size_t;
    using hasher = Hash;
    using key_equal = KeyEqual;
    using allocator_type = Alloc;
    using iterator = typename table_type::const_iterator;
    using const_iterator = typename table_type::const_iterator;
    multihashset() = default;
    explicit multihashset(size_type bucket_hint, const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {}
    template <class InputIt>
    multihashset(InputIt first, InputIt last, size_type bucket_hint = 0,
                 const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {
        insert(first, last);
    }
    multihashset(std::initializer_list<value_type> il, size_type bucket_hint = 0,
                 const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {
        insert(il);
    }

    allocator_type get_allocator() const { return table_.get_allocator(); }
    iterator begin() const noexcept { return table_.begin(); }
    iterator cbegin() const noexcept { return table_.cbegin(); }
    iterator end() const noexcept { return table_.end(); }
    iterator cend() const noexcept { return table_.cend(); }

    bool empty() const noexcept { return table_.empty(); }
    size_type size() const noexcept { return table_.size(); }
    iterator insert(const value_type& v) { return table_.insert_multi(v); }
    iterator insert(value_type&& v) { return table_.insert_multi(mystl::move(v)); }
    template <class InputIt>
    void insert(InputIt first, InputIt last) {
        for (; first != last; ++first) table_.insert_multi(*first);
    }

    void insert(std::initializer_list<value_type> il) { insert(il.begin(), il.end()); }
    template <class... Args>
    iterator emplace(Args&&... args) {
        return table_.emplace_multi(mystl::forward<Args>(args)...);
    }

    iterator erase(const_iterator pos) { return table_.erase(pos); }
    iterator erase(const_iterator first, const_iterator last) { return table_.erase(first, last); }
    size_type erase(const key_type& k) { return table_.erase_key_multi(k); }
    void clear() noexcept { table_.clear(); }
    void swap(multihashset& o) noexcept { table_.swap(o.table_); }
    iterator find(const Key& k) const { return table_.find(k); }
    bool contains(const Key& k) const { return table_.contains(k); }
    size_type count(const Key& k) const { return table_.count(k); }
    mystl::pair<iterator, iterator> equal_range(const Key& k) const {
        return table_.equal_range(k);
    }

    size_type bucket_count() const noexcept { return table_.bucket_count(); }
    float load_factor() const noexcept { return table_.load_factor(); }
    float max_load_factor() const noexcept { return table_.max_load_factor(); }
    void max_load_factor(float f) noexcept { table_.max_load_factor(f); }
    void rehash(size_type n) { table_.rehash(n); }
    void reserve(size_type n) { table_.reserve(n); }
private:
    table_type table_;
};

template <class K, class H, class E, class A>
void swap(multihashset<K, H, E, A>& a, multihashset<K, H, E, A>& b) noexcept { a.swap(b); }

}  // namespace mystl

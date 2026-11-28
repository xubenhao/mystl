// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// hashmap / hashset：链式哈希，键唯一。
// 迭代器为前向迭代器；rehash 会使迭代器失效（与 std::unordered_* 一致）。
#include <initializer_list>
#include <stdexcept>
#include "../core/pair.hpp"
#include "detail/hashtable.hpp"

namespace mystl {

// ------------------------------------------------------------------ hashmap
template <class Key, class T, class Hash = hash<Key>,
          class KeyEqual = equal_to<Key>, class Alloc = allocator<mystl::pair<const Key, T>>>
class hashmap {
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
    hashmap() = default;
    explicit hashmap(size_type bucket_hint, const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {}
    template <class InputIt>
    hashmap(InputIt first, InputIt last, size_type bucket_hint = 0,
            const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(),
            const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {
        insert(first, last);
    }
    hashmap(std::initializer_list<value_type> il, size_type bucket_hint = 0,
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
    // 若键已存在，返回<位置迭代器, false>，否则，返回<位置迭代器, true>
    mystl::pair<iterator, bool> insert(const value_type& v) { return table_.insert_unique(v); }
    mystl::pair<iterator, bool> insert(value_type&& v) { return table_.insert_unique(mystl::move(v)); }
    // 范围插入
    template <class InputIt>
    void insert(InputIt first, InputIt last) {
        for (; first != last; ++first) table_.insert_unique(*first);
    }
    void insert(std::initializer_list<value_type> il) { insert(il.begin(), il.end()); }
    // 插入
    template <class... Args>
    mystl::pair<iterator, bool> emplace(Args&&... args) {
        return table_.emplace_unique(mystl::forward<Args>(args)...);
    }
    // 移除指定位置，返回更新后位置迭代器
    iterator erase(const_iterator pos) { return table_.erase(pos); }
    // 移除范围，返回更新后位置迭代器
    iterator erase(const_iterator first, const_iterator last) { return table_.erase(first, last); }
    // 移除首个匹配节点
    size_type erase(const key_type& k) { return table_.erase_key_unique(k); }
    // 清理
    void clear() noexcept { table_.clear(); }
    // 交换
    void swap(hashmap& o) noexcept { table_.swap(o.table_); }
    // 基于键取得值；键不存在时，插入键-默认构造值，返回默认构造值；
    T& operator[](const Key& k) {
        auto it = table_.find(k);
        if (it != table_.end()) return it->second;
        return table_.emplace_unique(k, T()).first->second;
    }
    T& operator[](Key&& k) {
        auto it = table_.find(k);
        if (it != table_.end()) return it->second;
        return table_.emplace_unique(mystl::move(k), T()).first->second;
    }
    // 基于键取得值；键不存在时，抛出异常
    T& at(const Key& k) {
        auto it = table_.find(k);
        if (it == table_.end()) throw std::out_of_range("mystl::hashmap::at");
        return it->second;
    }
    const T& at(const Key& k) const {
        auto it = table_.find(k);
        if (it == table_.end()) throw std::out_of_range("mystl::hashmap::at");
        return it->second;
    }

    iterator find(const Key& k) { return table_.find(k); }
    const_iterator find(const Key& k) const { return table_.find(k); }
    // 分析键是否存在
    bool contains(const Key& k) const { return table_.contains(k); }
    // 键对应节点数
    size_type count(const Key& k) const { return table_.count(k) ? 1 : 0; }
    // 寻找键匹配节点范围
    mystl::pair<iterator, iterator> equal_range(const Key& k) { return table_.equal_range(k); }
    // 桶容量
    size_type bucket_count() const noexcept { return table_.bucket_count(); }
    // 当前负载因子
    float load_factor() const noexcept { return table_.load_factor(); }
    // 最大负载因子
    float max_load_factor() const noexcept { return table_.max_load_factor(); }
    // 最大负载因子设置
    void max_load_factor(float f) noexcept { table_.max_load_factor(f); }
    // 保证桶容量至少为n
    void rehash(size_type n) { table_.rehash(n); }
    // 保证桶的容量在当前最大负载下至少可以容纳n个元素
    void reserve(size_type n) { table_.reserve(n); }
    friend bool operator==(const hashmap& a, const hashmap& b) {
        if (a.size() != b.size()) return false;
        for (const auto& e : a) {
            auto it = b.find(e.first);
            if (it == b.end() || !(it->second == e.second)) return false;
        }
        return true;
    }
    friend bool operator!=(const hashmap& a, const hashmap& b) { return !(a == b); }
private:
    table_type table_;
};

// 容器交换
template <class K, class T, class H, class E, class A>
void swap(hashmap<K, T, H, E, A>& a, hashmap<K, T, H, E, A>& b) noexcept { a.swap(b); }

// ------------------------------------------------------------------ hashset
template <class Key, class Hash = hash<Key>, class KeyEqual = equal_to<Key>, class Alloc = allocator<Key>>
class hashset {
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
    // 键不可变：迭代器只提供 const 视图（与 std::unordered_set 一致）。
    using iterator = typename table_type::const_iterator;
    using const_iterator = typename table_type::const_iterator;
    hashset() = default;
    explicit hashset(size_type bucket_hint, const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {}
    template <class InputIt>
    hashset(InputIt first, InputIt last, size_type bucket_hint = 0,
            const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(),
            const Alloc& a = Alloc())
        : table_(bucket_hint, h, eq, a) {
        insert(first, last);
    }
    hashset(std::initializer_list<value_type> il, size_type bucket_hint = 0,
            const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(),
            const Alloc& a = Alloc())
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
    mystl::pair<iterator, bool> insert(const value_type& v) { return table_.insert_unique(v); }
    mystl::pair<iterator, bool> insert(value_type&& v) { return table_.insert_unique(mystl::move(v)); }
    template <class InputIt>
    void insert(InputIt first, InputIt last) {
        for (; first != last; ++first) table_.insert_unique(*first);
    }
    void insert(std::initializer_list<value_type> il) { insert(il.begin(), il.end()); }
    template <class... Args>
    mystl::pair<iterator, bool> emplace(Args&&... args) {
        return table_.emplace_unique(mystl::forward<Args>(args)...);
    }

    iterator erase(const_iterator pos) { return table_.erase(pos); }
    iterator erase(const_iterator first, const_iterator last) { return table_.erase(first, last); }
    size_type erase(const key_type& k) { return table_.erase_key_unique(k); }
    void clear() noexcept { table_.clear(); }
    void swap(hashset& o) noexcept { table_.swap(o.table_); }
    iterator find(const Key& k) const { return table_.find(k); }
    bool contains(const Key& k) const { return table_.contains(k); }
    size_type count(const Key& k) const { return table_.count(k) ? 1 : 0; }
    mystl::pair<iterator, iterator> equal_range(const Key& k) const {
        return table_.equal_range(k);
    }

    size_type bucket_count() const noexcept { return table_.bucket_count(); }
    float load_factor() const noexcept { return table_.load_factor(); }
    float max_load_factor() const noexcept { return table_.max_load_factor(); }
    void max_load_factor(float f) noexcept { table_.max_load_factor(f); }
    void rehash(size_type n) { table_.rehash(n); }
    void reserve(size_type n) { table_.reserve(n); }
    friend bool operator==(const hashset& a, const hashset& b) {
        if (a.size() != b.size()) return false;
        for (const auto& e : a)
            if (!b.contains(e)) return false;
        return true;
    }
    friend bool operator!=(const hashset& a, const hashset& b) { return !(a == b); }
private:
    table_type table_;
};

// 容器交换
template <class K, class H, class E, class A>
void swap(hashset<K, H, E, A>& a, hashset<K, H, E, A>& b) noexcept { a.swap(b); }

}  // namespace mystl

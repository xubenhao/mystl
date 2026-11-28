// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

// 链式哈希表底层（SGI/libstdc++ 风格）：
// - 全部节点串在一条全局单链表上，迭代就是沿 next 走，O(1) 步进；
// - 桶i非空时，buckets_[i] 保存桶 i 首节点的「前驱」指针（首桶前驱为 before_begin_）；桶i空时，buckets_[i] 为nullptr
//   桶首插入、删除、rehash 全是 O(1) 指针操作；
// - hash code 条件缓存（libstdc++ _Cache_hash_code 同策略）：
// 整型/指针键配默认快速哈希时不缓存（省每节点 8 字节，遍历 cache 流量更小）；符串等慢哈希缓存，比较与 rehash 免重算；
// - multi 插入将等值元素排在等价区间末尾，保证等价元素在链上连续（equal_range 语义成立的前提）。
// 上层 hashmap/hashset/multihash* 只是本类的薄封装。
#include <cstddef>

#include "../../core/allocator.hpp"
#include "../../core/functional.hpp"
#include "../../core/hash.hpp"
#include "../../core/iterator.hpp"
#include "../../core/pair.hpp"
#include "../../core/type_traits.hpp"
#include "../../core/utility.hpp"

namespace mystl {
namespace detail {

struct hash_node_base {
    hash_node_base* next;
};

// 节点：Cache 决定是否内嵌 hash_code（两种变体布局不同）。
template <class Value, bool Cache>
struct hash_node;

template <class Value>
struct hash_node<Value, true> : hash_node_base {
    std::size_t hash_code;
    Value value;
    template <class... Args>
    hash_node(std::size_t h, Args&&... args)
        : hash_code(h), value(mystl::forward<Args>(args)...) {}
};

template <class Value>
struct hash_node<Value, false> : hash_node_base {
    Value value;
    template <class... Args>
    hash_node(std::size_t /*h*/, Args&&... args)
        : value(mystl::forward<Args>(args)...) {}
};

// 直观说就是Hash是mystl::hash<Key>，Key是整形/指针，由于此时基于键计算哈希极快，此时不使用哈希缓存，可以节省节点缓存；其他场景使用缓存，提升效率。
template <class Key, class Hash>
struct cache_hash_code
    : bool_constant<!(is_same<Hash, mystl::hash<Key>>::value && (is_integral<Key>::value || is_pointer<Key>::value))> {};

// 素数桶数：弱化低位哈希分布不均的影响。
inline std::size_t next_prime(std::size_t n) {
    static const std::size_t primes[] = {
        2ul, 3ul, 5ul, 7ul, 11ul, 13ul, 17ul, 19ul, 23ul, 29ul, 31ul, 37ul, 41ul,
        43ul, 47ul, 53ul, 59ul, 61ul, 67ul, 71ul, 73ul, 79ul, 83ul, 89ul, 97ul,
        103ul, 109ul, 113ul, 127ul, 137ul, 139ul, 149ul, 157ul, 167ul, 179ul,
        193ul, 199ul, 211ul, 227ul, 241ul, 257ul, 277ul, 293ul, 313ul, 337ul,
        359ul, 383ul, 409ul, 439ul, 467ul, 503ul, 541ul, 577ul, 619ul, 661ul,
        709ul, 761ul, 823ul, 887ul, 953ul, 1031ul, 1109ul, 1193ul, 1289ul,
        1381ul, 1483ul, 1597ul, 1721ul, 1849ul, 1993ul, 2141ul, 2309ul, 2473ul,
        2657ul, 2861ul, 3079ul, 3307ul, 3557ul, 3821ul, 4127ul, 4451ul, 4801ul,
        5171ul, 5563ul, 6007ul, 6469ul, 6967ul, 7529ul, 8117ul, 8753ul, 9439ul,
        10177ul, 10973ul, 11831ul, 12763ul, 13763ul, 14851ul, 16033ul, 17317ul,
        18691ul, 20177ul, 21767ul, 23497ul, 25357ul, 27367ul, 29537ul, 31883ul,
        34421ul, 37171ul, 40127ul, 43331ul, 46771ul, 50527ul, 54577ul, 58967ul,
        63689ul, 68813ul, 74357ul, 80329ul, 86767ul, 93739ul, 101267ul, 109397ul,
        118163ul, 127637ul, 137851ul, 148867ul, 160741ul, 173549ul, 187417ul,
        202471ul, 218677ul, 236197ul, 255007ul, 275447ul, 297589ul, 321407ul,
        347267ul, 375223ul, 405397ul, 437909ul, 473027ul, 510979ul, 552097ul,
        596293ul, 644353ul, 696359ul, 752689ul, 813407ul, 878767ul, 949649ul,
        1025989ul, 1108499ul, 1197349ul, 1293263ul, 1396883ul, 1508741ul,
        1629571ul, 1760071ul, 1901041ul, 2053321ul, 2217799ul, 2395451ul,
        2587339ul, 2794603ul, 3018791ul, 3260579ul, 3522139ul, 3803293ul,
        4107479ul, 4435751ul, 4790947ul, 5174629ul, 5589001ul, 6037609ul,
        6521089ul, 7044319ul, 7606571ul, 8214973ul, 8871521ul, 9581887ul,
        10349317ul, 11178007ul, 12075217ul, 13042141ul, 14088607ul, 15213151ul,
        16429897ul, 17742989ul, 19163777ul, 20698531ul, 22356043ul, 24150457ul,
        26084293ul, 28177241ul, 30426271ul, 32859809ul, 35485973ul, 38327561ul,
        41397131ul, 44712053ul, 48300913ul, 52168591ul, 56354483ul, 60852577ul,
        65719619ul, 70971901ul, 76655057ul, 82794263ul, 89424151ul, 96561857ul,
        104308079ul, 112633253ul, 121633141ul, 131368831ul, 141892211ul,
        153260389ul, 165539033ul, 178767587ul, 193055113ul, 208439297ul,
        225106559ul, 243046019ul, 262425397ul, 283367119ul, 305999503ul,
        330415949ul, 356912317ul, 385307243ul, 415980721ul, 449225063ul,
        485128753ul, 523690333ul, 565361537ul, 610688797ul, 659380247ul,
        712071619ul, 769075319ul, 830407651ul, 896901259ul, 968632363ul,
        1046017433ul, 1129621723ul, 1219862917ul, 1317394669ul, 1422600301ul,
        1536651299ul, 1659049243ul, 1791242879ul, 1934079757ul, 2088410647ul,
        2254763659ul, 2435340001ul, 2630377201ul, 2841022291ul, 3068533123ul,
        3314242573ul, 3579650281ul, 3866303633ul, 4175918201ul, 4294967291ul
    };
    constexpr std::size_t kNumPrimes = sizeof(primes) / sizeof(primes[0]);
    // 查找第一个 >= n 的素数
    for (std::size_t i = 0; i < kNumPrimes; i++) {
        if (primes[i] >= n) {
            return primes[i];
        }
    }
    return primes[kNumPrimes - 1];
}

template <class Key, class Value, class ExtractKey, class Hash, class KeyEqual, class Alloc>
class hashtable {
    // 给到Key，Hash给出是否需要缓存键的哈希值
    static constexpr bool cache_code = cache_hash_code<Key, Hash>::value;
    using node = hash_node<Value, cache_code>;
    // 用给元素使用的分配器得到给node使用的分配器
    using node_alloc = typename allocator_traits<Alloc>::template rebind_alloc<node>;
    using node_traits = allocator_traits<node_alloc>;
    // 用给元素使用的分配器得到给hash_node_bash*使用的分配器
    using bucket_alloc = typename allocator_traits<Alloc>::template rebind_alloc<hash_node_base*>;
    using bucket_traits = allocator_traits<bucket_alloc>;
public:
    using key_type = Key;
    using value_type = Value;
    using allocator_type = Alloc;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using hasher = Hash;
    // 键一致性比较
    using key_equal = KeyEqual;

    template <bool Const>
    class iterator_impl {
    public:
        using iterator_category = forward_iterator_tag;
        using value_type = Value;
        using difference_type = std::ptrdiff_t;
        using pointer = conditional_t<Const, const Value*, Value*>;
        using reference = conditional_t<Const, const Value&, Value&>;

        iterator_impl() = default;
        explicit iterator_impl(hash_node_base* p) : p_(p) {}
        // 基于非常量迭代器构造常量迭代器
        template <bool C2, class = enable_if_t<Const && !C2>>
        iterator_impl(const iterator_impl<C2>& o) : p_(o.base_ptr()) {}

        reference operator*() const { return static_cast<node*>(p_)->value; }
        pointer operator->() const { return &static_cast<node*>(p_)->value; }
        iterator_impl& operator++() { p_ = p_->next; return *this; }
        iterator_impl operator++(int) { auto t = *this; p_ = p_->next; return t; }

        template <bool C2>
        bool operator==(const iterator_impl<C2>& o) const { return p_ == o.p_; }
        template <bool C2>
        bool operator!=(const iterator_impl<C2>& o) const { return p_ != o.p_; }
        hash_node_base* base_ptr() const { return p_; }
    private:
        hash_node_base* p_ = nullptr;
    };

    using iterator = iterator_impl<false>;
    using const_iterator = iterator_impl<true>;
    // -------------------------------------------------------------- 构造/析构
    explicit hashtable(size_type bucket_hint = 0, const Hash& h = Hash(), const KeyEqual& eq = KeyEqual(), const Alloc& a = Alloc())
        : alloc_(a), hash_(h), eq_(eq) {
        before_begin_.next = nullptr;
        init_buckets(bucket_hint == 0 ? 1 : bucket_hint);
    }

    hashtable(const hashtable& other)
        : alloc_(other.alloc_), hash_(other.hash_), eq_(other.eq_),
          max_load_factor_(other.max_load_factor_) {
        before_begin_.next = nullptr;
        // 确定桶的容量
        init_buckets(other.bucket_count_);
        // 确保桶容量搭配对应负载存储指定数量元素是合适的
        reserve(other.size_);
        // 逐个元素插入
        for (auto it = other.begin(); it != other.end(); ++it)
            emplace_multi_impl(*it);  // 保序复制（等价元素顺序一致）
    }

    hashtable(hashtable&& other) noexcept
        : before_begin_(other.before_begin_), buckets_(other.buckets_),
          bucket_count_(other.bucket_count_), size_(other.size_),
          max_load_factor_(other.max_load_factor_),
          next_resize_(other.next_resize_),
          alloc_(mystl::move(other.alloc_)), hash_(mystl::move(other.hash_)),
          eq_(mystl::move(other.eq_)) {
        // 把槽位指向哨兵的修正为指向本哈希的哨兵
        fix_before_begin_refs(other);
        other.before_begin_.next = nullptr;
        other.buckets_ = nullptr;
        other.bucket_count_ = 0;
        other.size_ = 0;
    }

    ~hashtable() {
        // 节点清理和释放
        clear_nodes();
        // 槽释放
        if (buckets_) {
            bucket_alloc ba(alloc_);
            bucket_traits::deallocate(ba, buckets_, bucket_count_);
        }
    }

    hashtable& operator=(const hashtable& other) {
        if (this != &other) {
            hashtable tmp(other);
            swap(tmp);
        }
        return *this;
    }

    // 窃取式交换
    hashtable& operator=(hashtable&& other) noexcept {
        if (this != &other) {
            // 节点清理
            clear_nodes();
            // 槽释放
            if (buckets_) {
                bucket_alloc ba(alloc_);
                bucket_traits::deallocate(ba, buckets_, bucket_count_);
            }
            // 窃取
            before_begin_.next = other.before_begin_.next;
            buckets_ = other.buckets_;
            bucket_count_ = other.bucket_count_;
            size_ = other.size_;
            max_load_factor_ = other.max_load_factor_;
            next_resize_ = other.next_resize_;
            alloc_ = mystl::move(other.alloc_);
            hash_ = mystl::move(other.hash_);
            eq_ = mystl::move(other.eq_);
            fix_before_begin_refs(other);
            // 被窃取方更新
            other.before_begin_.next = nullptr;
            other.buckets_ = nullptr;
            other.bucket_count_ = 0;
            other.size_ = 0;
        }
        return *this;
    }

    allocator_type get_allocator() const { return allocator_type(alloc_); }
    // ---------------------------------------------------------------- 迭代器
    // 首元素迭代器
    iterator begin() noexcept { return iterator(before_begin_.next); }
    const_iterator begin() const noexcept {
        return const_iterator(const_cast<hash_node_base*>(before_begin_.next));
    }
    const_iterator cbegin() const noexcept { return begin(); }
    // 尾后元素迭代器
    iterator end() noexcept { return iterator(nullptr); }
    const_iterator end() const noexcept { return const_iterator(nullptr); }
    const_iterator cend() const noexcept { return end(); }

    // ------------------------------------------------------------------ 容量
    bool empty() const noexcept { return size_ == 0; }
    size_type size() const noexcept { return size_; }

    // ------------------------------------------------------------------ 查找
    iterator find(const Key& k) {
        std::size_t h = hash_(k);
        // 寻找首个键匹配节点位置
        return iterator(find_node(bucket_index(h), k, h));
    }
    const_iterator find(const Key& k) const {
        std::size_t h = hash_(k);
        return const_iterator(find_node(bucket_index(h), k, h));
    }
    bool contains(const Key& k) const { return find(k) != end(); }
    // 统计和键匹配的节点数量
    size_type count(const Key& k) const {
        // 哈希
        std::size_t h = hash_(k);
        size_type bkt = bucket_index(h);
        node* first = find_node(bkt, k, h);
        if (!first) return 0;
        size_type n = 0;
        for (node* p = first; in_bucket(p, bkt); p = next_node(p)) {
            if (code_eq(p, h) && eq_(k, extract(p->value))) ++n;
            else break;  // 等价元素连续，首个不等即结束
        }
        return n;
    }

    // 寻找和键匹配的范围
    mystl::pair<const_iterator, const_iterator> equal_range(const Key& k) const {
        auto r = const_cast<hashtable*>(this)->equal_range(k);
        return {r.first, r.second};
    }

    mystl::pair<iterator, iterator> equal_range(const Key& k) {
        std::size_t h = hash_(k);
        size_type bkt = bucket_index(h);
        node* first = find_node(bkt, k, h);
        // 范围空
        if (!first) return {end(), end()};
        node* last = first;
        for (node* p = next_node(last); in_bucket(p, bkt); p = next_node(p)) {
            if (code_eq(p, h) && eq_(k, extract(p->value))) last = p;
            else break;
        }
        // 范围内首元素迭代器，范围尾后元素迭代器
        return {iterator(first), iterator(last->next)};
    }

    // ---------------------------------------------------------------- 插入
    // ---- unique：键已存在则返回 {既有元素, false}
    mystl::pair<iterator, bool> insert_unique(const Value& v) {
        return insert_unique_impl(v);
    }
    mystl::pair<iterator, bool> insert_unique(Value&& v) {
        return insert_unique_impl(mystl::move(v));
    }
    template <class... Args>
    mystl::pair<iterator, bool> emplace_unique(Args&&... args) {
        // 构造node
        node* n = create_node(0, mystl::forward<Args>(args)...);
        const Key& k = extract(n->value);
        std::size_t h = hash_(k);
        set_code(n, h);
        if (node* dup = find_node(bucket_index(h), k, h)) {
            destroy_node(n);
            return {iterator(dup), false};
        }
        // 扩容检测
        maybe_rehash(size_ + 1);
        insert_bucket_begin(bucket_index(h), n);
        ++size_;
        return {iterator(n), true};
    }

    // ---- multi：总是插入，等值元素挂到等价区间末尾
    // 支持重复键的插入
    iterator insert_multi(const Value& v) { return emplace_multi_impl(v); }
    iterator insert_multi(Value&& v) { return emplace_multi_impl(mystl::move(v)); }
    template <class... Args>
    iterator emplace_multi(Args&&... args) {
        return emplace_multi_impl(mystl::forward<Args>(args)...);
    }

    // ---------------------------------------------------------------- 删除
    // 移除指定位置元素，返回此位置更新后迭代器
    iterator erase(const_iterator pos) {
        node* cur = static_cast<node*>(pos.base_ptr());
        size_type bkt = bucket_index(code_of(cur));
        hash_node_base* prev = buckets_[bkt];
        while (prev->next != cur) prev = prev->next;
        hash_node_base* after = cur->next;
        unlink_range(prev, bkt, after);
        destroy_node(cur);
        --size_;
        return iterator(after);
    }

    // 移除范围内元素，返回更新后位置迭代器
    iterator erase(const_iterator first, const_iterator last) {
        while (first != last) first = erase(first);
        return iterator(last.base_ptr());
    }

    // 移除首个匹配节点
    size_type erase_key_unique(const Key& k) {
        auto it = find(k);
        if (it == end()) return 0;
        erase(it);
        return 1;
    }

    size_type erase_key_multi(const Key& k) {
        std::size_t h = hash_(k);
        size_type bkt = bucket_index(h);
        if (!buckets_[bkt]) return 0;
        // 找等价区间首节点及其前驱
        hash_node_base* prev = buckets_[bkt];
        hash_node_base* p = prev->next;
        // 先确定至少有一个匹配节点
        for (; p; prev = p, p = p->next) {
            node* n = static_cast<node*>(p);
            if (!in_bucket(n, bkt)) return 0;
            if (code_eq(n, h) && eq_(k, extract(n->value))) break;
        }
        if (!p) return 0;

        // 找等价区间末尾（不含）
        hash_node_base* q = p;
        size_type cnt = 0;
        for (; q; q = q->next) {
            node* n = static_cast<node*>(q);
            if (!in_bucket(n, bkt)) break;
            if (!(code_eq(n, h) && eq_(k, extract(n->value)))) break;
            ++cnt;
        }
        // 从桶内移除范围
        unlink_range(prev, bkt, q);
        for (hash_node_base* x = p; x != q;) {
            hash_node_base* nx = x->next;
            // 节点析构和释放
            destroy_node(static_cast<node*>(x));
            x = nx;
        }
        size_ -= cnt;
        return cnt;
    }

    void clear() noexcept {
        // 节点析构和释放
        clear_nodes();
        // 槽设置
        for (size_type i = 0; i < bucket_count_; ++i) buckets_[i] = nullptr;
        size_ = 0;
    }

    void swap(hashtable& o) noexcept {
        mystl::swap(before_begin_.next, o.before_begin_.next);
        mystl::swap(buckets_, o.buckets_);
        mystl::swap(bucket_count_, o.bucket_count_);
        mystl::swap(size_, o.size_);
        mystl::swap(max_load_factor_, o.max_load_factor_);
        mystl::swap(next_resize_, o.next_resize_);
        mystl::swap(alloc_, o.alloc_);
        mystl::swap(hash_, o.hash_);
        mystl::swap(eq_, o.eq_);
        // 槽前驱为哨兵节点的更新为指向自身的哨兵
        fix_before_begin_refs(o);
        o.fix_before_begin_refs(*this);
    }

    // ---------------------------------------------------------------- 桶接口
    size_type bucket_count() const noexcept { return bucket_count_; }
    // 当前负载    
    float load_factor() const noexcept {
        return bucket_count_ ? static_cast<float>(size_) / bucket_count_ : 0.f;
    }
    // 最大负载
    float max_load_factor() const noexcept { return max_load_factor_; }
    // 最大复杂设置
    void max_load_factor(float f) noexcept {
        max_load_factor_ = f;
        // 当前负载和容量下最大元素数
        next_resize_ = static_cast<size_type>(bucket_count_ * static_cast<double>(f));
    }

    // 把桶的容量扩展到至少为n
    void rehash(size_type n) {
        size_type target = next_prime(n);
        if (target == bucket_count_) return;
        // 按新的容量分配桶数组和初始化
        bucket_alloc ba(alloc_);
        hash_node_base** nb = bucket_traits::allocate(ba, target);
        for (size_type i = 0; i < target; ++i) nb[i] = nullptr;

        // 第一遍：按新桶分散成桶内局部链（桶内顺序反转，允许）
        hash_node_base* p = before_begin_.next;
        while (p) {
            hash_node_base* nx = p->next;
            // 计算节点在新哈希的索引
            size_type b = code_of(static_cast<node*>(p)) % target;
            // 头插法
            p->next = nb[b];
            nb[b] = p;
            p = nx;
        }
        // 第二遍：按桶序串回全局链，同时把 nb[i] 改写为前驱指针
        before_begin_.next = nullptr;
        // 全区前驱节点指针
        hash_node_base* prev = &before_begin_;
        for (size_type i = 0; i < target; ++i) {
            // 桶有元素
            if (hash_node_base* head = nb[i]) {
                // 设置其前驱
                prev->next = head;
                nb[i] = prev;  // 桶 i 的前驱
                // 此时prev为该桶尾元素指针，会成为后续元素桶的前驱
                while (prev->next) prev = prev->next;
            }
        }
        // 全局链表尾节点next为nullptr
        prev->next = nullptr;
        // 释放现有桶
        if (buckets_) bucket_traits::deallocate(ba, buckets_, bucket_count_);
        // 新的桶数组
        buckets_ = nb;
        bucket_count_ = target;
        // 新的元素上限
        next_resize_ = static_cast<size_type>(target * static_cast<double>(max_load_factor_));
    }

    // 保证桶的容量至少可以保证存储n个元素不会越过负载限制
    void reserve(size_type n) {
        size_type need = static_cast<size_type>(n / max_load_factor_) + 1;
        if (need > bucket_count_) rehash(need);
    }

private:
    // ------------------------------------------------------------------ 内部
    // 通过哈希值获取索引
    std::size_t bucket_index(std::size_t h) const { return h % bucket_count_; }
    // 从值对象提取键
    const Key& extract(const Value& v) const { return extract_(v); }
    // n的下个节点
    static node* next_node(node* n) { return static_cast<node*>(n->next); }
    // hash code 访问：缓存时读节点内存，未缓存（快速哈希）时即时重算。
    // 提取节点哈希
    std::size_t code_of(node* n) const {
        if constexpr (cache_code) return n->hash_code;
        else return hash_(extract(n->value));
    }
    // 有缓存时基于缓存比较，无缓存先返回true
    bool code_eq(node* n, std::size_t h) const {
        if constexpr (cache_code) return n->hash_code == h;
        else return true;  // 未缓存：直接进入键比较
    }
    // 节点支持哈希缓存再缓存
    static void set_code(node* n, std::size_t h) {
        if constexpr (cache_code) n->hash_code = h;
        else { (void)n; (void)h; }
    }
    // 节点有效且节点索引和bkt匹配时，返回true
    bool in_bucket(node* n, size_type bkt) const {
        return n && bucket_index(code_of(n)) == bkt;
    }
    // 从对应槽位寻找首个和k匹配的节点
    node* find_node(size_type bkt, const Key& k, std::size_t h) const {
        // 对应槽位非空
        if (!buckets_[bkt]) return nullptr;
        for (hash_node_base* p = buckets_[bkt]->next; p; p = p->next) {
            node* n = static_cast<node*>(p);
            // 当前实现所有节点串在一条全局单链表上，按桶号有序排列。
            // 沿着 next 走下去没有任何哨兵拦住你，走过本桶最后一个节点后可能进入了下一个桶的节点区间/遭遇nullptr
            if (!in_bucket(n, bkt)) break;
            // 键一致
            if (code_eq(n, h) && eq_(k, extract(n->value))) return n;
        }
        return nullptr;
    }
    // 节点创建
    template <class... Args>
    node* create_node(std::size_t h, Args&&... args) {
        node* n = node_traits::allocate(alloc_, 1);
        try {
            node_traits::construct(alloc_, n, h, mystl::forward<Args>(args)...);
        } catch (...) {
            node_traits::deallocate(alloc_, n, 1);
            throw;
        }
        return n;
    }

    void destroy_node(node* n) noexcept {
        // 析构
        node_traits::destroy(alloc_, n);
        // 内存释放
        node_traits::deallocate(alloc_, n, 1);
    }

    void clear_nodes() noexcept {
        // 首个元素节点
        hash_node_base* p = before_begin_.next;
        while (p) {
            hash_node_base* nx = p->next;
            destroy_node(static_cast<node*>(p));
            p = nx;
        }
        // 表示空表
        before_begin_.next = nullptr;
    }

    void init_buckets(size_type hint) {
        // 哈希桶容量
        bucket_count_ = next_prime(hint == 0 ? 1 : hint);
        bucket_alloc ba(alloc_);
        buckets_ = bucket_traits::allocate(ba, bucket_count_);
        for (size_type i = 0; i < bucket_count_; ++i) buckets_[i] = nullptr;
        // 尺寸达到此值出发扩容
        next_resize_ = static_cast<size_type>(bucket_count_ * static_cast<double>(max_load_factor_));
    }

    void maybe_rehash(size_type new_size) {
        // 新尺寸需先扩容
        if (new_size > next_resize_) {
            size_type min_buckets = static_cast<size_type>(new_size / static_cast<double>(max_load_factor_)) + 1;
            size_type grow = 2 * bucket_count_;
            // 至少翻倍+至少新容量下按最大负载本次无需再次扩容
            rehash(min_buckets > grow ? min_buckets : grow);
        }
    }

    // 桶首插入（libstdc++ _M_insert_bucket_begin 等价逻辑）。
    // 不变式 1：所有节点在一条全局单链表上，从before_begin_ 哨兵开始可以遍历所有元素。
    // 不变式 2（桶段连续）：全局链中同一桶的所有节点必然连续成段；
    // 不变式 3（前驱记录精确）：链上每一个"某桶段首节点"，它在链中的实际直接前驱，必须被 buckets_[该桶] 记录下来。
    // 注意：全局链的桶间顺序不做任何保证。
    void insert_bucket_begin(size_type bkt, node* n) {
        if (buckets_[bkt]) {
            // 桶非空：插到桶首（前驱之后）。
            n->next = buckets_[bkt]->next;
            buckets_[bkt]->next = n;
        } else {
            // 桶空：插到全局链首，并接管原链首桶的前驱职责。
            // n成为新的首节点，同时n也是bkt桶内首个节点
            n->next = before_begin_.next;
            before_begin_.next = n;
            // 对bkt桶内首元素前驱节点设置
            buckets_[bkt] = &before_begin_;
            // 对原来首节点（也是另一个桶的首节点）
            if (n->next) {
                size_type nb = bucket_index(code_of(next_node(n)));
                // 该桶首元素的前驱节点更新了
                buckets_[nb] = n;
            }
        }
    }

    // 摘除 prev 之后的节点（直到 after），并修复受影响桶的前驱指针。
    // 把前驱和后继间元素删除，这些元素位于一个桶
    void unlink_range(hash_node_base* prev, size_type bkt, hash_node_base* after) {
        // 保持全局单链表连续
        prev->next = after;
        if (after) {
            size_type ab = bucket_index(code_of(static_cast<node*>(after)));
            // 处理移除后after所在桶的前驱节点需要更新问题
            if (ab != bkt) {
                buckets_[ab] = prev;
                // 处理bkt桶内元素全部被删除完毕后桶的前驱节点更新问题
                // 如果buckets_[bkt] == prev，表明：prev不是bkt桶的元素
                // 结合ab != bkt
                // 综合，bkt桶内没元素了
                if (buckets_[bkt] == prev) buckets_[bkt] = nullptr;
            }
        } 
        // 只需处理bkt桶内元素全部被删除后桶的前驱节点更新问题
        // 若buckets_[bkt] != prev，prev必然bkt桶内元素
        else if (buckets_[bkt] == prev) {
            buckets_[bkt] = nullptr;
        }
    }

    // 存在匹配键时，不插入，返回匹配位置迭代器和false构成的pair
    template <class V>
    mystl::pair<iterator, bool> insert_unique_impl(V&& v) {
        // 提取键
        const Key& k = extract(v);
        // 计算哈希
        std::size_t h = hash_(k);
        // 寻找匹配节点
        if (node* dup = find_node(bucket_index(h), k, h))
            return {iterator(dup), false};
        // 若插入引起扩容，先扩容
        maybe_rehash(size_ + 1);
        // 构建新节点
        node* n = create_node(h, mystl::forward<V>(v));
        // 成为对应桶新的首节点
        insert_bucket_begin(bucket_index(h), n);
        ++size_;
        return {iterator(n), true};
    }

    // 返回新节点所在位置迭代器，相同键插入时，按插入顺序在链上排列
    template <class V>
    iterator emplace_multi_impl(V&& v) {
        // 构造节点
        node* n = create_node(0, mystl::forward<V>(v));
        // 提取键
        const Key& k = extract(n->value);
        // 键的哈希
        std::size_t h = hash_(k);
        // 支持缓存时，缓存哈希
        set_code(n, h);
        // 需要扩容时，先扩容
        maybe_rehash(size_ + 1);
        size_type bkt = bucket_index(h);
        // 寻找键匹配节点
        node* first = find_node(bkt, k, h);
        // 无匹配
        if (!first) {
            // 成为该桶首个节点
            insert_bucket_begin(bkt, n);
        } else {
            // 插到等价区间末尾，保持等值元素连续。
            node* last = first;
            for (node* p = next_node(last); in_bucket(p, bkt); p = next_node(p)) {
                // 记录桶内末个键匹配节点
                if (code_eq(p, h) && eq_(k, extract(p->value))) last = p;
                else break;
            }
            // 把新节点插入到last之后
            n->next = last->next;
            last->next = n;
            if (n->next) {
                size_type nb = bucket_index(code_of(next_node(n)));
                // 如果n下个节点属于另一个桶，更新此桶前驱节点
                if (nb != bkt) buckets_[nb] = n;
            }
        }
        ++size_;
        return iterator(n);
    }

    // 移动/交换后，buckets_ 中可能残留指向另一个表 before_begin_ 的前驱，需要回指。
    void fix_before_begin_refs(hashtable& former_owner) {
        // 对存储哨兵节点为前驱的进行更新
        for (size_type i = 0; i < bucket_count_; ++i)
            if (buckets_[i] == &former_owner.before_begin_) buckets_[i] = &before_begin_;
    }

    // 哨兵节点，全区链表首节点前驱
    hash_node_base before_begin_;
    // 哈希桶，桶非空时，桶内存储该桶首个节点的前驱节点地址
    hash_node_base** buckets_ = nullptr;
    size_type bucket_count_ = 0;
    // 有效元素数
    size_type size_ = 0;
    // 负载因子
    float max_load_factor_ = 1.0f;
    // 元素超过此值引发扩容
    size_type next_resize_ = 0;  // 超过即扩容的阈值（rehash 时预计算）
    // 节点分配器
    node_alloc alloc_;
    // 通过键获取哈希
    Hash hash_;
    // 键一致性比较
    KeyEqual eq_;
    // 从元素提取键
    ExtractKey extract_{};
};

}  // namespace detail
}  // namespace mystl

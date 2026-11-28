// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include "type_traits.hpp"

namespace mystl {
namespace detail {

// 整型求取哈希--MurmurHash3
// 高位混合-放大-高位混合-放大-高位混合
inline std::uint64_t mix64(std::uint64_t x) {
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}

// 字节数组求取哈希--MurmurHash2
inline std::uint64_t hash_bytes(const char* data, std::size_t len) {
    constexpr std::uint64_t m = 0xc6a4a7935bd1e995ULL;
    constexpr int r = 47;
    std::uint64_t h = 0x9e3779b97f4a7c15ULL ^ (len * m);
    const char* end = data + (len / 8) * 8;
    while (data != end) {
        std::uint64_t k;
        // 原始整型
        std::memcpy(&k, data, 8);  // 非对齐读取安全
        data += 8;
        // 放大
        k *= m;
        // 混合
        k ^= k >> r;
        // 放大
        k *= m;
        // 混合
        h ^= k;
        // 放大
        h *= m;
    }
    // 混合&放大
    switch (len & 7) {  // 尾部不足 8 字节的剩余
        case 7: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[6])) << 48; [[fallthrough]];
        case 6: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[5])) << 40; [[fallthrough]];
        case 5: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[4])) << 32; [[fallthrough]];
        case 4: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[3])) << 24; [[fallthrough]];
        case 3: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[2])) << 16; [[fallthrough]];
        case 2: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[1])) << 8;  [[fallthrough]];
        case 1: h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(data[0]));
                h *= m;
    }
    // 混合
    h ^= h >> r;
    // 放大
    h *= m;
    // 混合
    h ^= h >> r;
    return h;
}

}  // namespace detail

// 针对类型T的哈希
template <class T, class Enable = void>
struct hash;

// 只有T为整型，enable_if_t才是编译合法的，由于模板特性，T不为整型时，此模板不会出现在候选集合。
template <class T>
struct hash<T, enable_if_t<is_integral<T>::value>> {
    std::size_t operator()(T v) const {
        // 整型取哈希
        return static_cast<std::size_t>(detail::mix64(static_cast<std::uint64_t>(v)));
    }
};

// 只有T为浮点，此模板才会出现在候选集合。
template <class T>
struct hash<T, enable_if_t<is_floating_point<T>::value>> {
    std::size_t operator()(T v) const {
        // 0的哈希
        if (v == static_cast<T>(0)) return 0;  // 统一 +0.0 / -0.0
        std::uint64_t u = 0;
        if (sizeof(T) <= 4) {
            std::uint32_t u32;
            std::memcpy(&u32, &v, sizeof(u32));
            u = u32;
        } else {
            std::memcpy(&u, &v, sizeof(u));
        }
        // 按整型解释再取哈希
        return static_cast<std::size_t>(detail::mix64(u));
    }
};

// 模板偏特化
template <class T>
struct hash<T*> {
    std::size_t operator()(T* p) const {
        // 为指针计算哈希
        return static_cast<std::size_t>(detail::mix64(reinterpret_cast<std::uintptr_t>(p)));
    }
};

// 模板全特化
template <>
struct hash<std::string> {
    std::size_t operator()(const std::string& s) const {
        // 为字节数组计算哈希
        return static_cast<std::size_t>(detail::hash_bytes(s.data(), s.size()));
    }
};

// 模板全特化
template <>
struct hash<const char*> {
    std::size_t operator()(const char* s) const {
        // 为字节数组计算哈希
        return static_cast<std::size_t>(detail::hash_bytes(s, std::strlen(s)));
    }
};

}  // namespace mystl

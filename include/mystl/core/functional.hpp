// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

namespace mystl {

template <class T = void>
struct less {
    constexpr bool operator()(const T& a, const T& b) const { return a < b; }
};

template <class T = void>
struct greater {
    constexpr bool operator()(const T& a, const T& b) const { return a > b; }
};

template <class T = void>
struct equal_to {
    constexpr bool operator()(const T& a, const T& b) const { return a == b; }
};

}  // namespace mystl

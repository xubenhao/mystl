// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

#include "type_traits.hpp"
namespace mystl {

template <class T>
T&& declval() noexcept;

// 无论是左值还是右值，均返回 T 类型的右值引用
template <class T>
constexpr remove_reference_t<T>&& move(T&& t) noexcept {
    return static_cast<remove_reference_t<T>&&>(t);
}

// f(forward<T>(t))，t 是命名变量（99% 的用法）
// t是"声明为 T&& 的命名变量"——以t作实参引发调用时，是左值表达式，T& 能接
template <class T>
constexpr T&& forward(remove_reference_t<T>& t) noexcept {
    return static_cast<T&&>(t);
}

// forward<T>(produce())、forward<X>(X{})，forward<X&>(std::move(x))，只能匹配此项
// 临时量/prvalue，作为实参引发调用时，是右值表达式，T&& 能接，T&接不了，但const T&能接。
template <class T>
constexpr T&& forward(remove_reference_t<T>&& t) noexcept {
    return static_cast<T&&>(t);
}

// 泛型算法 swap：交换两个对象的值，要求 T 类型可移动构造且不抛异常
// 类型T支持移动语义时，采用移动语义交换；否则采用拷贝语义交换。
template <class T>
void swap(T& a, T& b) noexcept(is_nothrow_move_constructible<T>::value) {
    T tmp = mystl::move(a);
    a = mystl::move(b);
    b = mystl::move(tmp);
}

// 重新分配时选择移动还是拷贝：移动可能抛异常且可拷贝时退回拷贝，保证强异常安全。
template <class T>
constexpr conditional_t<!is_nothrow_move_constructible<T>::value && is_copy_constructible<T>::value, const T&, T&&>
move_if_noexcept(T& x) noexcept {
    return mystl::move(x);
}

// 泛型算法 exchange：将 obj 的值替换为 new_value，并返回 obj 的旧值
template <class T, class U = T>
T exchange(T& obj, U&& new_value) {
    T old = mystl::move(obj);
    obj = mystl::forward<U>(new_value);
    return old;
}

}  // namespace mystl

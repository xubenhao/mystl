// Copyright (c) 2026 Author:xbh Mail:xbh370970843@163.com.
// SPDX-License-Identifier: MIT

#pragma once

namespace mystl {

// integral_constant：封装常量值的类型。
template <class T, T v>
struct integral_constant {
    static constexpr T value = v;
    using value_type = T;
    using type = integral_constant;
    constexpr operator T() const noexcept { return v; }
    constexpr T operator()() const noexcept { return v; }
};

using true_type = integral_constant<bool, true>;
using false_type = integral_constant<bool, false>;

template <bool B>
using bool_constant = integral_constant<bool, B>;

// ---------------------------------------------------------------- enable_if
template <bool B, class T = void>
struct enable_if {};

template <class T>
struct enable_if<true, T> { using type = T; };

// 只有B为true时，enable_if_t<B, T>才有type成员类型，否则没有type成员类型。
template <bool B, class T = void>
using enable_if_t = typename enable_if<B, T>::type;

// --------------------------------------------------------------- conditional
template <bool B, class T, class F>
struct conditional { using type = T; };

template <class T, class F>
struct conditional<false, T, F> { using type = F; };

// B为true时，conditional_t<B, T, F>::type为T类型，否则为F类型。
template <bool B, class T, class F>
using conditional_t = typename conditional<B, T, F>::type;

// ---------------------------------------------------------- reference/cv 变换
template <class T> struct remove_reference      { using type = T; };

template <class T> struct remove_reference<T&>  { using type = T; };

template <class T> struct remove_reference<T&&> { using type = T; };
// 利用偏特化获取移除引用后的类型
template <class T> using remove_reference_t = typename remove_reference<T>::type;

template <class T> struct remove_const          { using type = T; };

template <class T> struct remove_const<const T> { using type = T; };
// 利用偏特化获取移除 const 限定符后的类型
template <class T> using remove_const_t = typename remove_const<T>::type;

template <class T> struct remove_volatile             { using type = T; };

template <class T> struct remove_volatile<volatile T> { using type = T; };

// 获取移除const volatile 限定符后的类型
template <class T>
struct remove_cv { using type = typename remove_volatile<remove_const_t<T>>::type; };
template <class T> using remove_cv_t = typename remove_cv<T>::type;

// ------------------------------------------------------------------ is_same
template <class T, class U> 
struct is_same : false_type {};

// 偏特化版本，当两个类型相同时，is_same<T, T>继承自true_type
template <class T> 
struct is_same<T, T> : true_type {};

// -------------------------------------------------------------- is_integral
namespace detail {
// 利用模板特化分析T是否为整型类型，默认继承自false_type
template <class T> 
struct is_integral_helper : false_type {};
template <> 
struct is_integral_helper<bool> : true_type {};
template <> 
struct is_integral_helper<char> : true_type {};
template <> 
struct is_integral_helper<signed char> : true_type {};
template <> 
struct is_integral_helper<unsigned char> : true_type {};
template <> 
struct is_integral_helper<wchar_t> : true_type {};
template <> 
struct is_integral_helper<char16_t> : true_type {};
template <> 
struct is_integral_helper<char32_t> : true_type {};
template <> 
struct is_integral_helper<short> : true_type {};
template <> 
struct is_integral_helper<unsigned short> : true_type {};
template <> 
struct is_integral_helper<int> : true_type {};
template <> 
struct is_integral_helper<unsigned int> : true_type {};
template <> 
struct is_integral_helper<long> : true_type {};
template <> 
struct is_integral_helper<unsigned long> : true_type {};
template <> 
struct is_integral_helper<long long> : true_type {};
template <> 
struct is_integral_helper<unsigned long long> : true_type {};

// 利用模板特化分析T是否为浮点类型，默认继承自false_type
template <class T> 
struct is_floating_helper : false_type {};
template <> 
struct is_floating_helper<float> : true_type {};
template <> 
struct is_floating_helper<double> : true_type {};
template <> 
struct is_floating_helper<long double> : true_type {};
}  // namespace detail

// 特性萃取：T是否为整型类型，继承自true_type或false_type
template <class T>
struct is_integral : detail::is_integral_helper<remove_cv_t<T>> {};

// 特性萃取：T是否为浮点类型，继承自true_type或false_type
template <class T>
struct is_floating_point : detail::is_floating_helper<remove_cv_t<T>> {};

// 特性萃取：T是否为算术类型，继承自true_type或false_type
template <class T>
struct is_arithmetic
    : integral_constant<bool, is_integral<T>::value || is_floating_point<T>::value> {};

template <class T> 
struct is_pointer_helper : false_type {};
template <class T> 
struct is_pointer_helper<T*> : true_type {};

// 特性萃取：T是否为指针类型，继承自true_type或false_type
template <class T> 
struct is_pointer : is_pointer_helper<remove_cv_t<T>> {};

// ------------------------------------------------------- 编译器内建属性萃取
// 特性萃取：T是否为平凡拷贝类型，继承自true_type或false_type
template <class T>
struct is_trivially_copyable
    : integral_constant<bool, __is_trivially_copyable(T)> {};

// GCC 使用 __has_trivial_destructor，Clang 使用 __is_trivially_destructible。
// 特性萃取：T是否为平凡析构类型，继承自true_type或false_type
#if defined(__clang__)
template <class T>
struct is_trivially_destructible
    : integral_constant<bool, __is_trivially_destructible(T)> {};
#else
template <class T>
struct is_trivially_destructible
    : integral_constant<bool, __has_trivial_destructor(T)> {};
#endif

// 特性萃取：T是否可用模板中可变参数部分构造，继承自true_type或false_type
template <class T, class... Args>
struct is_constructible
    : integral_constant<bool, __is_constructible(T, Args...)> {};

// 特性萃取：T是否可拷贝构造，继承自true_type或false_type
template <class T>
struct is_copy_constructible
    : integral_constant<bool, __is_constructible(T, const T&)> {};

// 特性萃取：T是否可移动构造，继承自true_type或false_type
template <class T>
struct is_move_constructible
    : integral_constant<bool, __is_constructible(T, T&&)> {};

// 特性萃取：T是否可不抛异常移动构造，继承自true_type或false_type
template <class T>
struct is_nothrow_move_constructible
    : integral_constant<bool, __is_nothrow_constructible(T, T&&)> {};

// ------------------------------------------------------------- is_convertible
namespace detail {
template <class T>
T&& declval_helper() noexcept;  // 不定义，仅用于 unevaluated context

template <class From, class To>
auto test_convertible(int) -> decltype(static_cast<To>(declval_helper<From>()), true_type());
template <class, class>
auto test_convertible(...) -> false_type;
}  // namespace detail

// 借助模板SFINAE（替换失败不是错误）
// 1.从From转换为To是合法的，则test_convertible(int)优先匹配，返回true_type。
// 2.从From转换为To是非法的，则test_convertible(int)从候选中移除，匹配test_convertible(...)，返回false_type。
template <class From, class To>
struct is_convertible : decltype(detail::test_convertible<From, To>(0)) {};

// --------------------------------------------------------------------- void_t
template <class...>
using void_t = void;

}  // namespace mystl

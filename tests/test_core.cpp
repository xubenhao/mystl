// 基础设施测试：type_traits / utility / iterator / allocator。
#include <mystl/core/allocator.hpp>
#include <mystl/core/iterator.hpp>
#include <mystl/core/type_traits.hpp>
#include <mystl/core/utility.hpp>
#include <mystl/containers/list.hpp>
#include <mystl/containers/vector.hpp>

#include <cstddef>
#include <string>
#include "mini_test.hpp"

namespace {

struct NonTrivial {
    NonTrivial() : x(0) {}
    NonTrivial(const NonTrivial&) {}
    int x;
};

// 统计型分配器：验证容器所有堆内存都经过注入的分配器。
template <class T>
struct CountingAlloc {
    using value_type = T;
    template <class U>
    struct rebind { using other = CountingAlloc<U>; };

    static inline long allocations = 0;
    static inline long deallocations = 0;
    CountingAlloc() = default;
    template <class U>
    CountingAlloc(const CountingAlloc<U>&) {}
    T* allocate(std::size_t n) {
        ++allocations;
        return static_cast<T*>(::operator new(n * sizeof(T)));
    }
    void deallocate(T* p, std::size_t) {
        ++deallocations;
        ::operator delete(p);
    }
    std::size_t max_size() const { return static_cast<std::size_t>(-1) / sizeof(T); }
};
template <class T, class U>
bool operator==(const CountingAlloc<T>&, const CountingAlloc<U>&) { return true; }
template <class T, class U>
bool operator!=(const CountingAlloc<T>&, const CountingAlloc<U>&) { return false; }

}  // namespace

static_assert(mystl::is_integral<int>::value, "int is integral");
static_assert(mystl::is_integral<const unsigned long>::value, "const ulong is integral");
static_assert(!mystl::is_integral<float>::value, "float is not integral");
static_assert(!mystl::is_integral<int*>::value, "int* is not integral");
static_assert(mystl::is_floating_point<double>::value, "double is floating");
static_assert(mystl::is_pointer<int*>::value, "int* is pointer");
static_assert(!mystl::is_pointer<int>::value, "int is not pointer");
static_assert(mystl::is_same<mystl::remove_reference_t<int&>, int>::value, "remove &");
static_assert(mystl::is_same<mystl::remove_reference_t<int&&>, int>::value, "remove &&");
static_assert(mystl::is_same<mystl::remove_cv_t<const volatile int>, int>::value, "remove cv");
static_assert(mystl::is_same<mystl::conditional_t<true, int, double>, int>::value, "conditional t");
static_assert(mystl::is_same<mystl::conditional_t<false, int, double>, double>::value, "conditional f");
static_assert(mystl::is_trivially_copyable<int>::value, "int trivially copyable");
static_assert(!mystl::is_trivially_copyable<NonTrivial>::value, "NonTrivial not trivial");
static_assert(!mystl::is_trivially_destructible<std::string>::value, "string not trivially destructible");
static_assert(mystl::is_convertible<int*, const int*>::value, "T* -> const T*");
static_assert(!mystl::is_convertible<const int*, int*>::value, "const T* -/-> T*");
static_assert(mystl::is_nothrow_move_constructible<std::string>::value, "string nothrow move");

namespace {

int forward_probe(int& x) { return x + 1; }
int forward_probe(int&& x) { return x + 2; }

template <class T>
int forward_wrapper(T&& x) { return forward_probe(mystl::forward<T>(x)); }

}  // namespace

MT_TEST(utility_move_forward) {
    int a = 1;
    MT_CHECK_EQ(forward_wrapper(a), 2);   // 左值 -> 左值重载 x+1
    MT_CHECK_EQ(forward_wrapper(10), 12); // 右值 -> 右值重载 x+2
    int x = 5, y = 9;
    mystl::swap(x, y);
    MT_CHECK_EQ(x, 9);
    MT_CHECK_EQ(y, 5);
    std::string s = "hello";
    std::string t = mystl::move(s);
    MT_CHECK_EQ(t, "hello");
}

MT_TEST(iterator_reverse_and_distance) {
    mystl::vector<int> v;
    for (int i = 0; i < 10; ++i) v.push_back(i);
    // 反向遍历
    int expect = 9;
    for (auto rit = v.rbegin(); rit != v.rend(); ++rit) {
        MT_CHECK_EQ(*rit, expect--);
    }

    // 随机访问迭代器 distance O(1)
    MT_CHECK_EQ(mystl::distance(v.begin(), v.end()), 10);
    // 双向迭代器 distance / advance
    mystl::list<int> l;
    for (int i = 0; i < 10; ++i) l.push_back(i);
    MT_CHECK_EQ(mystl::distance(l.begin(), l.end()), 10);
    auto it = l.begin();
    mystl::advance(it, 4);
    MT_CHECK_EQ(*it, 4);
    mystl::advance(it, -2);
    MT_CHECK_EQ(*it, 2);
    // reverse_iterator 的算术
    auto rit = v.rbegin() + 3;
    MT_CHECK_EQ(*rit, 6);
    MT_CHECK_EQ(v.rend() - v.rbegin(), 10);
}

MT_TEST(allocator_custom_injection) {
    CountingAlloc<int>::allocations = 0;
    CountingAlloc<int>::deallocations = 0;
    {
        mystl::vector<int, CountingAlloc<int>> v;
        for (int i = 0; i < 1000; ++i) v.push_back(i);
        v.insert(v.begin() + 10, 5, 42);
        v.erase(v.begin(), v.begin() + 3);
        MT_CHECK_EQ(v.size(), 1002);
    }
    MT_CHECK(CountingAlloc<int>::allocations > 0);
    // 一开始对应一次分配
    // 每次扩容是一次分配+释放
    // 结束对应一次释放
    MT_CHECK_EQ(CountingAlloc<int>::allocations, CountingAlloc<int>::deallocations);
    // list 节点也应走 rebind 后的分配器
    CountingAlloc<int>::allocations = 0;
    CountingAlloc<int>::deallocations = 0;
    {
        mystl::list<int, CountingAlloc<int>> l;
        for (int i = 0; i < 100; ++i) l.push_back(i);
        l.sort();
        l.clear();
    }
    MT_CHECK_EQ(CountingAlloc<int>::allocations, CountingAlloc<int>::deallocations);
}

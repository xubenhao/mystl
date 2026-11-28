#pragma once

// 轻量测试框架：单头文件、零依赖。
// MT_TEST 注册用例，MT_CHECK / MT_CHECK_EQ 断言，main 中调用 mt::run_all()。
#include <cstdio>
#include <exception>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace mt {

struct TestCase {
    std::string name;
    void (*fn)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

inline long& check_count() { static long c = 0; return c; }
inline long& fail_count() { static long c = 0; return c; }

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

inline void report_failure(const char* file, int line, const std::string& msg) {
    std::printf("  [FAIL] %s:%d  %s\n", file, line, msg.c_str());
    ++fail_count();
}

inline void check_true(bool cond, const char* expr, const char* file, int line) {
    ++check_count();
    if (!cond) report_failure(file, line, std::string("check failed: ") + expr);
}

template <class A, class B>
void check_eq(const A& a, const B& b, const char* ea, const char* eb,
              const char* file, int line) {
    ++check_count();
    using C = std::common_type_t<A, B>;  // 统一类型，避免符号比较警告
    if (!(static_cast<C>(a) == static_cast<C>(b))) {
        std::ostringstream os;
        os << "expected " << ea << " == " << eb << "  (got " << a << " vs " << b << ")";
        report_failure(file, line, os.str());
    }
}

inline int run_all() {
    int passed = 0, failed = 0;
    for (auto& tc : registry()) {
        long before = fail_count();
        std::printf("[ RUN  ] %s\n", tc.name.c_str());
        try {
            tc.fn();
        } catch (const std::exception& e) {
            report_failure("?", 0, std::string("unexpected exception: ") + e.what());
        } catch (...) {
            report_failure("?", 0, "unknown exception");
        }
        if (fail_count() == before) {
            std::printf("[  OK  ] %s\n", tc.name.c_str());
            ++passed;
        } else {
            std::printf("[FAILED] %s\n", tc.name.c_str());
            ++failed;
        }
    }
    std::printf("==================================================\n");
    std::printf("cases: %d passed, %d failed | checks: %ld, failures: %ld\n",
                passed, failed, check_count(), fail_count());
    return failed == 0 ? 0 : 1;
}

}  // namespace mt

#define MT_TEST(name)                                        \
    static void name();                                      \
    static ::mt::Registrar registrar_##name(#name, &name);   \
    static void name()

#define MT_CHECK(cond) ::mt::check_true((cond), #cond, __FILE__, __LINE__)
#define MT_CHECK_EQ(a, b) ::mt::check_eq((a), (b), #a, #b, __FILE__, __LINE__)

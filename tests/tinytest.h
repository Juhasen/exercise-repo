/*
 * tinytest.h - single header test framework for fwpe
 *
 * Usage:
 *   #include "tinytest.h"
 *   TT_TEST(parses_any) { TT_CHECK(1 + 1 == 2); TT_CHECK_EQ(3, 3); }
 *   int main() { return tt_run_all(); }
 *
 * A failing check reports file:line and the test goes on; the
 * process exit code is the number of failed tests (0 = all passed).
 */
#ifndef TINYTEST_H
#define TINYTEST_H

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace tt {

struct TestCase {
    const char* name;
    void (*fn)();
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

inline int& current_failures()
{
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back(TestCase{name, fn}); }
};

inline void report_failure(const char* file, int line, const std::string& what)
{
    std::printf("    FAIL %s:%d: %s\n", file, line, what.c_str());
    current_failures()++;
}

template <typename A, typename B>
inline void check_eq(const A& a, const B& b, const char* ea, const char* eb, const char* file, int line)
{
    if (!(a == b)) {
        report_failure(file, line, std::string(ea) + " == " + eb);
    }
}

inline void check_str_eq(const std::string& a, const std::string& b, const char* file, int line)
{
    if (a != b) {
        report_failure(file, line, "\"" + a + "\" == \"" + b + "\"");
    }
}

} // namespace tt

#define TT_CONCAT2(a, b) a##b
#define TT_CONCAT(a, b) TT_CONCAT2(a, b)

#define TT_TEST(name)                                                   \
    static void name();                                                 \
    static tt::Registrar TT_CONCAT(tt_reg_, name)(#name, &name);        \
    static void name()

#define TT_CHECK(expr)                                                  \
    do {                                                                \
        if (!(expr)) {                                                  \
            tt::report_failure(__FILE__, __LINE__, #expr);              \
        }                                                               \
    } while (0)

#define TT_CHECK_EQ(a, b) tt::check_eq((a), (b), #a, #b, __FILE__, __LINE__)
#define TT_CHECK_STR(a, b) tt::check_str_eq((a), (b), __FILE__, __LINE__)

inline int tt_run_all()
{
    int failedTests = 0;
    for (const tt::TestCase& t : tt::registry()) {
        tt::current_failures() = 0;
        std::printf("[ RUN  ] %s\n", t.name);
        t.fn();
        if (tt::current_failures() == 0) {
            std::printf("[  OK  ] %s\n", t.name);
        } else {
            std::printf("[ FAIL ] %s\n", t.name);
            failedTests++;
        }
    }
    std::printf("%d test(s), %d failed\n", (int)tt::registry().size(), failedTests);
    return failedTests;
}

#endif /* TINYTEST_H */

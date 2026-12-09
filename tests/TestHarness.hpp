#pragma once

#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace testharness {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failureCount() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(std::string name, std::function<void()> body) {
        registry().push_back({std::move(name), std::move(body)});
    }
};

inline void reportFailure(const char* what, const char* file, int line) {
    ++failureCount();
    std::cout << "    " << file << ':' << line << ": CHECK failed: " << what << '\n';
}
}  // namespace testharness

#define TH_CONCAT_IMPL(a, b) a##b
#define TH_CONCAT(a, b) TH_CONCAT_IMPL(a, b)

// --- TEST_CASE ------------------------------------------------------------

#define TH_TEST_CASE_IMPL(name, fn)                                             \
    static void fn();                                                           \
    static const ::testharness::Registrar TH_CONCAT(fn, _registrar){name, &fn}; \
    static void fn()

#define TEST_CASE(name) TH_TEST_CASE_IMPL(name, TH_CONCAT(th_test_, __LINE__))

// --- Assertions -----------------------------------------------------------

#define CHECK(expr)                                                           \
    do {                                                                      \
        if (!(expr)) ::testharness::reportFailure(#expr, __FILE__, __LINE__); \
    } while (false)

#define CHECK_THROWS(expr, ExceptionType)                                                      \
    do {                                                                                       \
        bool th_caught = false;                                                                \
        try {                                                                                  \
            (void)(expr);                                                                      \
        } catch (const ExceptionType&) {                                                       \
            th_caught = true;                                                                  \
        } catch (...) {                                                                        \
        }                                                                                      \
        if (!th_caught)                                                                        \
            ::testharness::reportFailure(#expr " throws " #ExceptionType, __FILE__, __LINE__); \
    } while (false)

#define CHECK_NOTHROW(expr)                                                            \
    do {                                                                               \
        try {                                                                          \
            (void)(expr);                                                              \
        } catch (...) {                                                                \
            ::testharness::reportFailure(#expr " does not throw", __FILE__, __LINE__); \
        }                                                                              \
    } while (false)

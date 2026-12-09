#include <cstddef>
#include <cstdlib>
#include <exception>
#include <iostream>

#include "TestHarness.hpp"

int main() {
    const auto& tests = testharness::registry();
    std::size_t passed = 0;

    for (const auto& test : tests) {
        const int failuresBefore = testharness::failureCount();
        try {
            test.body();
        } catch (const std::exception& e) {  // a test must never crash the runner
            ++testharness::failureCount();
            std::cout << "    unexpected exception: " << e.what() << '\n';
        } catch (...) {
            ++testharness::failureCount();
            std::cout << "    unexpected non-standard exception\n";
        }

        const bool ok = testharness::failureCount() == failuresBefore;
        if (ok) ++passed;
        std::cout << (ok ? "[ PASS ] " : "[ FAIL ] ") << test.name << '\n';
    }

    std::cout << '\n' << passed << '/' << tests.size() << " tests passed\n";
    // A non-zero exit code is how CTest (and CI) knows something failed
    return passed == tests.size() ? EXIT_SUCCESS : EXIT_FAILURE;
}
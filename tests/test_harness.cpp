// Self-tests: prove the harness itself works before we trust it with real tests.
#include <stdexcept>

#include "TestHarness.hpp"

TEST_CASE("Harness: CHECK passes on a true expression") {
    CHECK(1 + 1 == 2);
}

TEST_CASE("Harness: CHECK_THROWS passes when the expected exception is thrown") {
    CHECK_THROWS([] { throw std::invalid_argument("expected"); }(), std::invalid_argument);
}

TEST_CASE("Harness: CHECK_THROWS also catches derived exception types") {
    CHECK_THROWS([] { throw std::invalid_argument("derived"); }(), std::logic_error);
}

TEST_CASE("Harness: CHECK_NOTHROW passes when nothing is thrown") {
    CHECK_NOTHROW([] { return 42; }());
}
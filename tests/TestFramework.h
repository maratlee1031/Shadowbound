#pragma once

// A minimal unit-test harness: TEST(name) { CHECK(...); } registers a test; main() runs them all.

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace test {

struct Case {
    const char* name;
    std::function<void()> body;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { registry().push_back({name, std::move(body)}); }
};

struct Failure {
    std::string message;
};

inline int& failedChecks() {
    static int n = 0;
    return n;
}

[[noreturn]] inline void fail(const char* file, int line, const std::string& what) {
    std::ostringstream os;
    os << file << ":" << line << ": " << what;
    throw Failure{os.str()};
}

// all of them; with `only`, those with it in their names; with "2/5", the second of five shares, to run side by side
inline int runAll(const std::string& only = "") {
    int failed = 0;
    std::size_t ran = 0, i = 0, share = 0, shares = 0;
    char slash = 0;
    if (std::istringstream is(only); !(is >> share >> slash >> shares) || slash != '/' || shares == 0) shares = 0;
    for (const Case& c : registry()) {
        if (shares > 0 ? i++ % shares != share % shares : std::string(c.name).find(only) == std::string::npos) continue;
        ++ran;
        try {
            c.body();
            std::cout << "  ok    " << c.name << "\n";
        } catch (const Failure& f) {
            ++failed;
            std::cout << "  FAIL  " << c.name << "\n        " << f.message << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "  FAIL  " << c.name << "\n        unexpected exception: " << e.what() << "\n";
        }
    }
    std::cout << (ran - failed) << "/" << ran << " tests passed\n";
    return failed == 0 ? 0 : 1;
}

}  // namespace test

#define TEST_CONCAT2(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT2(a, b)
#define TEST(name)                                                                        \
    static void TEST_CONCAT(test_fn_, __LINE__)();                                        \
    static test::Registrar TEST_CONCAT(test_reg_, __LINE__)(name, TEST_CONCAT(test_fn_, __LINE__)); \
    static void TEST_CONCAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) test::fail(__FILE__, __LINE__, "CHECK(" #cond ")");  \
    } while (0)

#define CHECK_EQ(a, b)                                                                     \
    do {                                                                                   \
        const auto& va_ = (a);                                                             \
        const auto& vb_ = (b);                                                             \
        if (!(va_ == vb_)) {                                                               \
            std::ostringstream os_;                                                        \
            os_ << "CHECK_EQ(" #a ", " #b ") got " << va_ << " vs " << vb_;                \
            test::fail(__FILE__, __LINE__, os_.str());                                     \
        }                                                                                  \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                              \
    do {                                                                                   \
        const double va_ = (a), vb_ = (b);                                                 \
        if (std::fabs(va_ - vb_) > (eps)) {                                                \
            std::ostringstream os_;                                                        \
            os_ << "CHECK_NEAR(" #a ", " #b ") got " << va_ << " vs " << vb_;              \
            test::fail(__FILE__, __LINE__, os_.str());                                     \
        }                                                                                  \
    } while (0)

#define CHECK_THROWS(expr, ExceptionType)                                                  \
    do {                                                                                   \
        bool thrown_ = false;                                                              \
        try {                                                                              \
            (void)(expr);                                                                  \
        } catch (const ExceptionType&) {                                                   \
            thrown_ = true;                                                                \
        }                                                                                  \
        if (!thrown_) test::fail(__FILE__, __LINE__, "expected " #ExceptionType " from " #expr); \
    } while (0)

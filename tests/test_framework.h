#ifndef SCHEDULER_TEST_FRAMEWORK_H
#define SCHEDULER_TEST_FRAMEWORK_H

#include <iostream>
#include <string>
#include <cmath>
#include <stdexcept>

int scheduler_tests_passed = 0;
int scheduler_tests_failed = 0;

#define TEST_CASE(name) void test_##name()

#define RUN_TEST(name) \
    try { \
        std::cout << "[RUN] " << #name << "... "; \
        test_##name(); \
        std::cout << "\033[32mPASSED\033[0m\n"; \
        scheduler_tests_passed++; \
    } catch (const std::exception& e) { \
        std::cout << "\033[31mFAILED\033[0m\n"; \
        std::cerr << "  Error: " << e.what() << "\n"; \
        scheduler_tests_failed++; \
    }

#define ASSERT_TRUE(expr) \
    if (!(expr)) throw std::runtime_error(std::string("ASSERT_TRUE failed: ") + #expr)

#define ASSERT_FALSE(expr) \
    if ((expr)) throw std::runtime_error(std::string("ASSERT_FALSE failed: ") + #expr)

#define ASSERT_EQ(a, b) \
    if (!((a) == (b))) throw std::runtime_error(std::string("ASSERT_EQ failed: ") + #a + " != " + #b)

#define ASSERT_NOT_NULL(ptr) \
    if ((ptr) == nullptr) throw std::runtime_error(std::string("ASSERT_NOT_NULL failed: ") + #ptr)

#define ASSERT_NULL(ptr) \
    if ((ptr) != nullptr) throw std::runtime_error(std::string("ASSERT_NULL failed: ") + #ptr)

#define ASSERT_NEAR(a, b, eps) \
    if (std::abs((a) - (b)) > (eps)) throw std::runtime_error(std::string("ASSERT_NEAR failed: ") + #a + " !~= " + #b)

#define ASSERT_THROW(expr, exc_type) \
    do { \
        bool caught = false; \
        try { expr; } catch (const exc_type&) { caught = true; } catch (...) {} \
        if (!caught) throw std::runtime_error(std::string("ASSERT_THROW failed: ") + #expr + " did not throw " + #exc_type); \
    } while (0)

void print_test_results() {
    std::cout << "\n========================================\n";
    std::cout << "Results: \033[32m" << scheduler_tests_passed
              << " passed\033[0m, \033[31m" << scheduler_tests_failed << " failed\033[0m\n";
    std::cout << "========================================\n";
}

#endif


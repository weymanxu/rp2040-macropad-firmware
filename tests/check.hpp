// check.hpp — a tiny test framework so the tests need nothing but a C++ compiler.
//
//   TEST(name) { CHECK(x == 1); CHECK_EQ(a, b); }
//
// Every TEST is registered automatically and run by test_main.cpp.
#pragma once

#include <cstdio>

struct TestCase {
    const char* name;
    void (*fn)();
    TestCase* next;
};

TestCase*& test_list();
int& test_failures();

struct TestRegistrar {
    TestCase tc;
    TestRegistrar(const char* name, void (*fn)()) : tc{name, fn, nullptr} {
        tc.next = test_list();
        test_list() = &tc;
    }
};

#define TEST(name)                                         \
    static void name();                                    \
    static TestRegistrar registrar_##name(#name, &name);   \
    static void name()

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            ++test_failures();                                                   \
        }                                                                        \
    } while (0)

#define CHECK_EQ(actual, expected)                                               \
    do {                                                                         \
        const long long a_ = static_cast<long long>(actual);                     \
        const long long e_ = static_cast<long long>(expected);                   \
        if (a_ != e_) {                                                          \
            std::printf("    FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__,  \
                        __LINE__, #actual, a_, e_);                              \
            ++test_failures();                                                   \
        }                                                                        \
    } while (0)

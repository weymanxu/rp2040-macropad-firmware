#include "check.hpp"

TestCase*& test_list() {
    static TestCase* head = nullptr;
    return head;
}

int& test_failures() {
    static int failures = 0;
    return failures;
}

int main() {
    int ran = 0;
    int failed_tests = 0;
    for (TestCase* t = test_list(); t != nullptr; t = t->next) {
        const int before = test_failures();
        t->fn();
        const bool ok = test_failures() == before;
        std::printf("%s %s\n", ok ? "  pass" : "  FAIL", t->name);
        if (!ok) ++failed_tests;
        ++ran;
    }
    std::printf("\n%d tests, %d failed\n", ran, failed_tests);
    return failed_tests == 0 ? 0 : 1;
}

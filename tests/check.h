#pragma once

#include <iostream>
#include <string_view>
#include <type_traits>
#include <vector>

// A minimal test framework. TEST("name") { ... } registers a test, main() (main.cpp) runs all of them. A failed check is
// reported and the test goes on.
namespace check {

struct Test {
    char const* name;
    void (*run)();
};
inline std::vector<Test> tests;
inline int               checks   = 0;
inline int               failures = 0;

struct Register {
    Register(char const* name, void (*run)()) { tests.push_back({name, run}); }
};

inline void fail(char const* file, int line, std::string_view what) {
    ++failures;
    std::cout << "  " << file << ":" << line << ": " << what << "\n";
}

template <class T>
void print(T const& value) {
    if constexpr (std::is_enum_v<T>) std::cout << static_cast<long long>(value);
    else if constexpr (std::is_same_v<T, bool>) std::cout << (value ? "true" : "false");
    else std::cout << value;
}

template <class A, class B>
void equal(char const* file, int line, char const* what, A const& actual, B const& expected) {
    ++checks;
    if (actual == expected) return;
    fail(file, line, what);
    std::cout << "    actual:   ";
    print(actual);
    std::cout << "\n    expected: ";
    print(expected);
    std::cout << "\n";
}

} // namespace check

#define XBF_JOIN2(a, b) a##b
#define XBF_JOIN(a, b) XBF_JOIN2(a, b)
#define TEST(name)                                                                                                     \
    static void                  XBF_JOIN(test, __LINE__)();                                                           \
    static check::Register const XBF_JOIN(registered, __LINE__){name, &XBF_JOIN(test, __LINE__)};                      \
    static void                  XBF_JOIN(test, __LINE__)()

#define CHECK(...)                                                                                                     \
    do {                                                                                                               \
        ++check::checks;                                                                                               \
        if (!(__VA_ARGS__)) check::fail(__FILE__, __LINE__, #__VA_ARGS__);                                             \
    } while (0)
#define CHECK_EQ(actual, expected) check::equal(__FILE__, __LINE__, #actual " == " #expected, actual, expected)

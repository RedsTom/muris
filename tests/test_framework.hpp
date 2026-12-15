#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace test {

struct Case {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Case>& cases() {
    static std::vector<Case> list;
    return list;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) {
        cases().push_back(Case{name, std::move(fn)});
    }
};

inline void fail(const char* file, int line, const std::string& msg) {
    ++failures();
    std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, msg.c_str());
}

} // namespace test

#define TEST_CASE(name) \
    static void name(); \
    static test::Registrar reg_##name(#name, name); \
    static void name()

#define CHECK(cond) \
    do { \
        if (!(cond)) test::fail(__FILE__, __LINE__, #cond); \
    } while (0)

#define CHECK_EQ(a, b) \
    do { \
        const auto& _a = (a); \
        const auto& _b = (b); \
        if (!(_a == _b)) test::fail(__FILE__, __LINE__, std::string(#a " == " #b)); \
    } while (0)

// Minimal assert-style test framework (no external dependencies).
// TEST(name) registers a function; CHECK(cond) records a failure without aborting.
#pragma once
#include <string>
#include <vector>

namespace testfw {
struct TestCase { std::string name; void (*fn)(); };
std::vector<TestCase>& registry();       // all registered tests
void reportFailure(const char* expr, const char* file, int line);
struct Registrar {                       // adds a test at static-init time
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};
}

#define TEST(name) \
    static void name(); \
    static testfw::Registrar name##_registrar(#name, name); \
    static void name()

#define CHECK(cond) \
    do { if (!(cond)) testfw::reportFailure(#cond, __FILE__, __LINE__); } while (0)

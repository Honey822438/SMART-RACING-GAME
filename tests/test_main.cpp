// Test runner: runs every registered TEST and prints PASS/FAIL per case.
// Optional argument: a substring; only tests whose name contains it are run.
#include "TestFramework.h"
#include <iostream>
#include <string>

namespace testfw {
static int g_failuresInCurrent = 0;
std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
void reportFailure(const char* expr, const char* file, int line) {
    ++g_failuresInCurrent;
    std::cout << "    CHECK failed: " << expr << "  (" << file << ":" << line << ")\n";
}
}

int main(int argc, char** argv) {
    std::string filter = argc > 1 ? argv[1] : "";
    int passed = 0, failed = 0;
    for (const auto& t : testfw::registry()) {
        if (!filter.empty() && t.name.find(filter) == std::string::npos) continue;
        testfw::g_failuresInCurrent = 0;
        std::cout << std::flush;  // so output is not lost if a test crashes
        t.fn();
        bool ok = (testfw::g_failuresInCurrent == 0);
        std::cout << (ok ? "PASS " : "FAIL ") << t.name << std::endl;
        (ok ? passed : failed)++;
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed, "
              << (passed + failed) << " total\n";
    return failed == 0 ? 0 : 1;
}

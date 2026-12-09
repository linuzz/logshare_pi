#pragma once

// A minimal check helper for the core ctests: EXPECT counts and reports,
// and each test file's main returns CheckResult().

#include <iostream>

namespace check {
inline int g_passed = 0;
inline int g_failed = 0;

inline void Expect(bool condition, const char* text, const char* file, int line) {
    if (condition) {
        ++g_passed;
        return;
    }
    ++g_failed;
    std::cerr << "FAIL " << file << ":" << line << ": " << text << "\n";
}

inline int Result(const char* name) {
    std::cout << name << ": " << g_passed << " passed, " << g_failed << " failed\n";
    return g_failed == 0 ? 0 : 1;
}
}  // namespace check

#define EXPECT(condition) ::check::Expect((condition), #condition, __FILE__, __LINE__)

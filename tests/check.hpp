#pragma once

#include <iostream>

// Minimal test support, so the build needs no downloaded dependency.
inline int failures = 0;

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            ++failures;                                                             \
            std::cerr << __FILE__ << ':' << __LINE__ << ": failed: " #condition "\n"; \
        }                                                                           \
    } while (false)

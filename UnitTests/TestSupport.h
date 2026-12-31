/**
 * @file TestSupport.h
 * @brief Minimalno prijavljivanje rezultata bez test framework-a ili STL-a.
 */
#pragma once

#include <stdio.h>

inline bool CheckTest(const char* name, bool passed)
{
    printf("  [%s] %s\n", passed ? "PASS" : "FAIL", name);
    return passed;
}

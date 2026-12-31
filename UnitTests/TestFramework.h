/**
 * @file TestFramework.h
 * @brief Mali okvir za testove bez STL-a. Test se sam prijavljuje: TEST(ime) { CHECK(...); }
 */
#pragma once

#include "Common.h"
#include <stdio.h>

struct TestCase
{
    /** @brief leakCheck: u Debug-u test pada ako posle njega ostane zauzeta memorija. */
    TestCase(const char* name, void (*run)(), bool leakCheck);

    const char* name;
    void (*run)();
    bool leakCheck;
    TestCase* next;
};

extern int g_failures;

#define TEST_IMPL(testName, leak) \
    static void testName(); \
    static TestCase testName##_case(#testName, testName, leak); \
    static void testName()

#define TEST(testName) TEST_IMPL(testName, true)
/* Za testove koji ostavljaju trajno stanje (mreza, globalno stanje ClientLib-a). */
#define TEST_NO_LEAKCHECK(testName) TEST_IMPL(testName, false)

#define CHECK(condition) \
    do { if (!(condition)) { ++g_failures; printf("    PALO %s:%d: %s\n", __FILE__, __LINE__, #condition); } } while (0)

#define REQUIRE(condition) \
    do { if (!(condition)) { ++g_failures; printf("    PALO %s:%d: %s\n", __FILE__, __LINE__, #condition); return; } } while (0)

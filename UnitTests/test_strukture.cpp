/**
 * @file test_strukture.cpp
 * @brief Prijavljuje grupe testova za HashMap, CircularBuffer i Queue u pokretac.
 */
#include "TestFramework.h"
#include "Tests.h"

TEST(strukture_hashmap) { CHECK(RunHashMapTests()); }
TEST(strukture_circularbuffer) { CHECK(RunCircularBufferTests()); }
TEST(strukture_queue) { CHECK(RunQueueTests()); }

/**
 * @file HashMap.cpp
 * @brief Ne-template deo hash mape.
 */
#include "HashMap.h"

uint32_t HashString(const char* text)
{
    uint32_t hash = 2166136261u;
    for (; *text != '\0'; ++text)
    {
        hash ^= (uint8_t)*text;
        hash *= 16777619u;
    }
    return hash;
}

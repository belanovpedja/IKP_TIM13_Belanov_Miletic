/**
 * @file main.cpp
 * @brief Pokretac unit testova za HashMap, CircularBuffer i Queue.
 */
#include "Common.h"
#include "Tests.h"
#include <stdio.h>

int main()
{
    printf("UnitTests: %s\n", CommonLibVersion());

    int failed = 0;
    if (!RunHashMapTests()) ++failed;
    if (!RunCircularBufferTests()) ++failed;
    if (!RunQueueTests()) ++failed;

    if (failed == 0)
        printf("Rezultat: svi testovi su prosli.\n");
    else
        printf("Rezultat: %d grupa testova nije prosla.\n", failed);
    return failed == 0 ? 0 : 1;
}

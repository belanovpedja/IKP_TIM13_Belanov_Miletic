/**
 * @file CircularBufferTests.cpp
 * @brief Unit testovi za kapacitet, FIFO redosled i kruzno prepisivanje.
 */
#include "Tests.h"
#include "TestSupport.h"
#include "CircularBuffer.h"

bool RunCircularBufferTests()
{
    printf("CircularBuffer:\n");
    bool allPassed = true;

    CircularBuffer<int> invalid(0);
    if (!CheckTest("kapacitet nula je nevalidan", !invalid.IsValid()))
        allPassed = false;

    CircularBuffer<int> buffer(3);
    if (!CheckTest("pocetno stanje je prazno", buffer.IsValid() && buffer.IsEmpty() &&
                   !buffer.IsFull() && buffer.Size() == 0))
        allPassed = false;

    bool pushed = buffer.PushBack(1) && buffer.PushBack(2) && buffer.PushBack(3);
    int* first = buffer.At(0);
    int* last = buffer.At(2);
    if (!CheckTest("prihvata elemente do kapaciteta", pushed && buffer.IsFull() &&
                   buffer.Size() == 3 && first != NULL && *first == 1 &&
                   last != NULL && *last == 3))
        allPassed = false;

    bool rejected = !buffer.PushBack(4) && buffer.Size() == 3;
    if (!CheckTest("odbija unos kada je pun", rejected))
        allPassed = false;

    int value = 0;
    bool popped = buffer.PopFront(&value) && value == 1;
    bool wrapped = buffer.PushBack(4);
    int* at0 = buffer.At(0);
    int* at1 = buffer.At(1);
    int* at2 = buffer.At(2);
    wrapped = wrapped && at0 != NULL && *at0 == 2 && at1 != NULL && *at1 == 3 &&
              at2 != NULL && *at2 == 4;
    if (!CheckTest("PopFront pa PushBack cuvaju FIFO redosled kroz wrap", popped && wrapped))
        allPassed = false;

    int values[3] = { 0, 0, 0 };
    bool fifo = buffer.PopFront(&values[0]) && buffer.PopFront(&values[1]) &&
                buffer.PopFront(&values[2]) && values[0] == 2 && values[1] == 3 &&
                values[2] == 4 && buffer.IsEmpty() && !buffer.PopFront();
    if (!CheckTest("praznjenje vraca FIFO vrednosti", fifo))
        allPassed = false;
    return allPassed;
}

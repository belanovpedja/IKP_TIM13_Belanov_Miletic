/**
 * @file QueueTests.cpp
 * @brief Unit testovi za FIFO Queue.
 */
#include "Tests.h"
#include "TestSupport.h"
#include "Queue.h"

bool RunQueueTests()
{
    printf("Queue:\n");
    bool allPassed = true;
    Queue<int> queue;

    if (!CheckTest("pocetni red je prazan", queue.IsEmpty() && queue.Size() == 0 &&
                   queue.Front() == NULL && !queue.Pop()))
        allPassed = false;

    bool pushed = queue.Push(10) && queue.Push(20) && queue.Push(30);
    int* front = queue.Front();
    if (!CheckTest("Push dodaje elemente i Front pokazuje prvi", pushed &&
                   queue.Size() == 3 && !queue.IsEmpty() && front != NULL && *front == 10))
        allPassed = false;

    int value = 0;
    bool first = queue.Pop(&value) && value == 10 && queue.Front() != NULL && *queue.Front() == 20;
    bool second = queue.Pop(&value) && value == 20;
    bool third = queue.Pop(&value) && value == 30;
    if (!CheckTest("Pop vraca elemente FIFO redosledom", first && second && third &&
                   queue.IsEmpty() && queue.Size() == 0))
        allPassed = false;

    bool reused = queue.Push(40) && queue.Push(50);
    queue.Clear();
    bool reusable = queue.IsEmpty() && queue.Size() == 0 && queue.Push(60) &&
                    queue.Pop(&value) && value == 60;
    if (!CheckTest("Clear prazni red koji se moze ponovo koristiti", reused && reusable))
        allPassed = false;
    return allPassed;
}

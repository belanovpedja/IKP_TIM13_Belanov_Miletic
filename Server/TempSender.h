/**
 * @file TempSender.h
 * @brief PRIVREMENO: jedna nit koja prazni izlazne redove.
 *
 * Zamenjuje se Thread Pool-om (ugovor je opisan u Session.h). Mana: spor klijent
 * zaustavlja isporuku svima.
 */
#pragma once

#include "Queue.h"
#include "Session.h"

class TempSender
{
public:
    TempSender() : items_(0, 0x7FFFFFFF) {}
    bool Start();
    /** @brief ReadyCallback; context je TempSender*. */
    static void Ready(Session* session, void* context);

private:
    static DWORD WINAPI Run(LPVOID self);

    CriticalSection lock_;
    Semaphore items_;
    Queue<Session*> ready_;
};

/**
 * @file ThreadPool.h
 * @brief Zajednicki pool niti za slanje poruka iz izlaznih redova sesija.
 *
 * Session::Push zakazuje sesiju samo jednom dok se njen red prazni. Red spremnih
 * sesija je intruzivan (koristi link u Session), pa callback ne alocira memoriju
 * i bezbedan je kada se pozove dok GroupLock jos postoji.
 */
#pragma once

#include "Session.h"

class ThreadPool
{
public:
    explicit ThreadPool(size_t workerCount = 4);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    /** @brief Pokrece radnike. Vraca false ako neki WinAPI resurs ne moze da se napravi. */
    bool Start();
    /**
     * @brief Zaustavlja radnike nakon praznjenja zakazanih izlaznih redova.
     * Pozvati tek kada server zaustavi sve niti koje mogu pozvati Ready.
     */
    void Stop();

    /** @brief ReadyCallback; context je ThreadPool*. Ne obavlja mrezni I/O. */
    static void Ready(Session* session, void* context);

private:
    static DWORD WINAPI Worker(LPVOID self);

    CriticalSection lock_;
    Event readyEvent_;
    Session* head_;
    Session* tail_;
    HANDLE* workers_;
    size_t workerCount_;
    size_t startedWorkers_;
    bool started_;
    bool stopping_;
};

/**
 * @file Sync.h
 * @brief RAII omotaci za WinAPI sinhronizaciju: kriticna sekcija, semafor i event.
 *
 * Objekti se ne mogu kopirati (svaki je vlasnik svog handle-a) i sami oslobadaju
 * resurs u destruktoru.
 *
 * Redosled zakljucavanja na serveru (nikad obrnuto):
 *     ClientsLock -> GroupsLock -> GroupLock -> ClientQueueLock
 * Nijedan lock se ne drzi dok traje send()/recv().
 */
#pragma once

#include "Common.h"

/** @brief Vlasnik jedne CRITICAL_SECTION (rekurzivna za istu nit). */
class CriticalSection
{
public:
    CriticalSection();
    ~CriticalSection();
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

    /** @brief Ulazi u sekciju; blokira dok je drzi druga nit. */
    void Enter();
    /** @brief Izlazi iz sekcije; poziva ga samo nit koja je drzi. */
    void Leave();

private:
    CRITICAL_SECTION cs_;
};

/** @brief Zakljucava sekciju u konstruktoru, a otkljucava na kraju bloka. */
class LockGuard
{
public:
    explicit LockGuard(CriticalSection& section);
    ~LockGuard();
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    CriticalSection& section_;
};

/** @brief Brojacki semafor (npr. broj zahteva u RequestQueue). */
class Semaphore
{
public:
    /** @brief Pravi semafor; uspeh proveriti sa IsValid(). */
    Semaphore(LONG initialCount, LONG maxCount);
    ~Semaphore();
    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    bool IsValid() const;
    /** @brief Ceka i umanjuje brojac. @return false ako je isteklo vreme ili je doslo do greske. */
    bool Wait(DWORD timeoutMs = INFINITE);
    /** @brief Uvecava brojac za count. @return false ako bi se presao maxCount. */
    bool Release(LONG count = 1);
    /** @brief Handle za WaitForMultipleObjects (npr. uz event za gasenje). */
    HANDLE Handle() const;

private:
    HANDLE handle_;
};

/** @brief WinAPI event, na pocetku nesignaliziran. */
class Event
{
public:
    /**
     * @brief Pravi event; uspeh proveriti sa IsValid().
     * @param manualReset true: ostaje signaliziran i budi sve niti (npr. gasenje);
     *                    false: budi jednu nit i sam se resetuje.
     */
    explicit Event(bool manualReset);
    ~Event();
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    bool IsValid() const;
    bool Set();
    bool Reset();
    /** @brief Ceka signal. @return false ako je isteklo vreme ili je doslo do greske. */
    bool Wait(DWORD timeoutMs = INFINITE);
    /** @brief Handle za WaitForMultipleObjects. */
    HANDLE Handle() const;

private:
    HANDLE handle_;
};

/**
 * @file Sync.cpp
 * @brief Implementacija omotaca iz Sync.h.
 */
#include "Sync.h"

/* Kratko vrtenje pre blokiranja smanjuje broj context switch-eva kod kratkih sekcija. */
static const DWORD SPIN_COUNT = 4000;

/* ---------------------------- CriticalSection ---------------------------- */

CriticalSection::CriticalSection()
{
    /* Na Windows Vista i novijim ovaj poziv uvek uspeva. */
    (void)InitializeCriticalSectionAndSpinCount(&cs_, SPIN_COUNT);
}

CriticalSection::~CriticalSection() { DeleteCriticalSection(&cs_); }

void CriticalSection::Enter() { EnterCriticalSection(&cs_); }

void CriticalSection::Leave() { LeaveCriticalSection(&cs_); }

/* ------------------------------- LockGuard ------------------------------- */

LockGuard::LockGuard(CriticalSection& section) : section_(section) { section_.Enter(); }

LockGuard::~LockGuard() { section_.Leave(); }

/* ------------------------------- Semaphore ------------------------------- */

Semaphore::Semaphore(LONG initialCount, LONG maxCount)
    : handle_(CreateSemaphoreW(NULL, initialCount, maxCount, NULL))
{
}

Semaphore::~Semaphore()
{
    if (handle_ != NULL)
        CloseHandle(handle_);
}

bool Semaphore::IsValid() const { return handle_ != NULL; }

bool Semaphore::Wait(DWORD timeoutMs) { return WaitForSingleObject(handle_, timeoutMs) == WAIT_OBJECT_0; }

bool Semaphore::Release(LONG count) { return ReleaseSemaphore(handle_, count, NULL) != FALSE; }

HANDLE Semaphore::Handle() const { return handle_; }

/* --------------------------------- Event --------------------------------- */

Event::Event(bool manualReset)
    : handle_(CreateEventW(NULL, manualReset ? TRUE : FALSE, FALSE, NULL))
{
}

Event::~Event()
{
    if (handle_ != NULL)
        CloseHandle(handle_);
}

bool Event::IsValid() const { return handle_ != NULL; }

bool Event::Set() { return SetEvent(handle_) != FALSE; }

bool Event::Reset() { return ResetEvent(handle_) != FALSE; }

bool Event::Wait(DWORD timeoutMs) { return WaitForSingleObject(handle_, timeoutMs) == WAIT_OBJECT_0; }

HANDLE Event::Handle() const { return handle_; }

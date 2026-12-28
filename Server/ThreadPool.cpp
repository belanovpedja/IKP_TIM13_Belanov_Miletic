/**
 * @file ThreadPool.cpp
 */
#include "ThreadPool.h"
#include "Net.h"
#include <new>

static const size_t DEFAULT_WORKER_COUNT = 4;
static const size_t MAX_WORKER_COUNT = 64;

ThreadPool::ThreadPool(size_t workerCount)
    : readyEvent_(true), head_(NULL), tail_(NULL), workers_(NULL),
      workerCount_(workerCount == 0 ? DEFAULT_WORKER_COUNT : workerCount),
      startedWorkers_(0), started_(false), stopping_(false)
{
    if (workerCount_ > MAX_WORKER_COUNT) workerCount_ = MAX_WORKER_COUNT;
}

ThreadPool::~ThreadPool()
{
    Stop();
}

bool ThreadPool::Start()
{
    if (started_) return true;
    if (!readyEvent_.IsValid() || workerCount_ == 0) return false;

    workers_ = new (std::nothrow) HANDLE[workerCount_];
    if (workers_ == NULL) return false;

    stopping_ = false;
    readyEvent_.Reset();
    for (startedWorkers_ = 0; startedWorkers_ < workerCount_; ++startedWorkers_)
    {
        workers_[startedWorkers_] = CreateThread(NULL, 0, Worker, this, 0, NULL);
        if (workers_[startedWorkers_] == NULL)
        {
            {
                LockGuard guard(lock_);
                stopping_ = true;
                readyEvent_.Set();
            }
            for (size_t i = 0; i < startedWorkers_; ++i)
            {
                WaitForSingleObject(workers_[i], INFINITE);
                CloseHandle(workers_[i]);
            }
            delete[] workers_;
            workers_ = NULL;
            startedWorkers_ = 0;
            {
                LockGuard guard(lock_);
                stopping_ = false;
                readyEvent_.Reset();
            }
            return false;
        }
    }

    started_ = true;
    return true;
}

void ThreadPool::Stop()
{
    if (!started_) return;

    {
        LockGuard guard(lock_);
        stopping_ = true;
        readyEvent_.Set();
    }

    /* The manual-reset event wakes every worker; queued sessions are drained first. */
    for (size_t i = 0; i < startedWorkers_; ++i)
    {
        WaitForSingleObject(workers_[i], INFINITE);
        CloseHandle(workers_[i]);
    }

    delete[] workers_;
    workers_ = NULL;
    startedWorkers_ = 0;
    started_ = false;
}

void ThreadPool::Ready(Session* session, void* context)
{
    ThreadPool* self = static_cast<ThreadPool*>(context);
    if (session == NULL || self == NULL) return;

    {
        LockGuard guard(self->lock_);
        session->readyNext_ = NULL;
        if (self->tail_ != NULL) self->tail_->readyNext_ = session;
        else self->head_ = session;
        self->tail_ = session;
        self->readyEvent_.Set();
    }
}

DWORD WINAPI ThreadPool::Worker(LPVOID parameter)
{
    ThreadPool* self = static_cast<ThreadPool*>(parameter);
    for (;;)
    {
        if (!self->readyEvent_.Wait()) return 1;

        Session* session = NULL;
        {
            LockGuard guard(self->lock_);
            if (self->head_ != NULL)
            {
                session = self->head_;
                self->head_ = session->readyNext_;
                if (self->head_ == NULL) self->tail_ = NULL;
                session->readyNext_ = NULL;
            }
            else if (self->stopping_) return 0;
            else self->readyEvent_.Reset();
        }

        if (session == NULL) continue;

        /* This session's scheduled flag prevents another worker handling its socket. */
        while (Message* message = session->Next())
        {
            if (SendFrame(session->Socket(), message->Type(), message->Payload(), message->Size()) != NET_OK)
                session->Shutdown();
            message->Release();
        }
        session->Release();
    }
}

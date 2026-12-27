/**
 * @file RequestQueue.cpp
 */
#include "RequestQueue.h"

RequestQueue::~RequestQueue()
{
    SendRequest request;
    while (buffer_.PopFront(&request)) delete[] request.data;
}

bool RequestQueue::Push(const SendRequest& request)
{
    if (!free_.Wait()) return false;
    {
        LockGuard guard(lock_);
        buffer_.PushBack(request);
    }
    return items_.Release();
}

bool RequestQueue::Pop(SendRequest* request)
{
    if (!items_.Wait()) return false;
    {
        LockGuard guard(lock_);
        buffer_.PopFront(request);
    }
    return free_.Release();
}

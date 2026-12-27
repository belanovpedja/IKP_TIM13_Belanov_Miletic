/**
 * @file RequestQueue.h
 * @brief Zajednicki kruzni bafer zahteva za slanje: puni ga TK niti, prazni TOZ.
 */
#pragma once

#include "CircularBuffer.h"
#include "Common.h"
#include "Sync.h"

class Group;

/** @brief Jedan SendMessage zahtev; data pripada onom ko drzi zahtev (delete[]). */
struct SendRequest
{
    Group* group;
    uint8_t* data;
    uint32_t size;
};

class RequestQueue
{
public:
    explicit RequestQueue(size_t capacity)
        : buffer_(capacity), items_(0, (LONG)capacity), free_((LONG)capacity, (LONG)capacity) {}
    ~RequestQueue();

    bool IsValid() const { return buffer_.IsValid() && items_.IsValid() && free_.IsValid(); }
    /** @brief Blokira dok je bafer pun. */
    bool Push(const SendRequest& request);
    /** @brief Blokira dok je bafer prazan. */
    bool Pop(SendRequest* request);

private:
    CircularBuffer<SendRequest> buffer_;
    CriticalSection lock_;
    Semaphore items_;
    Semaphore free_;
};

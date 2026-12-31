/**
 * @file Message.h
 * @brief Gotov okvir ka klijentu sa brojacem referenci.
 *
 * Isti objekat dele bafer grupe i izlazni redovi; brise se kada ga svi puste.
 */
#pragma once

#include "Common.h"
#include "Protocol.h"

class Message
{
public:
    /* Fabrike vracaju objekat sa brojacem 1, ili NULL ako nema memorije. */
    static Message* Response(uint16_t requestType, uint16_t status);
    static Message* Deliver(const char* group, uint64_t id, const void* data, uint32_t size);
    static Message* Missed(const char* group, uint64_t first, uint64_t last);

    void AddRef();
    void Release();

    uint16_t Type() const { return type_; }
    const uint8_t* Payload() const { return payload_; }
    uint32_t Size() const { return size_; }
    const char* Group() const { return group_; }
    uint64_t Id() const { return id_; }   /**< za MissedNotice: poslednji propusteni */
    uint64_t First() const { return first_; } /**< samo MissedNotice: prvi propusteni */

private:
    Message() : refs_(1), type_(0), size_(0), id_(0), first_(0), payload_(NULL) { group_[0] = '\0'; }
    ~Message() { delete[] payload_; }
    static Message* Allocate(uint16_t type, uint32_t size);

    volatile LONG refs_;
    uint16_t type_;
    uint32_t size_;
    uint64_t id_;
    uint64_t first_;
    char group_[MAX_NAME_LENGTH + 1];
    uint8_t* payload_;
};

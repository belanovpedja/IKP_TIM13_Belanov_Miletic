/**
 * @file Message.cpp
 */
#include "Message.h"
#include "Endian.h"
#include "Net.h"
#include <new>
#include <string.h>

Message* Message::Allocate(uint16_t type, uint32_t size)
{
    Message* m = new (std::nothrow) Message();
    if (m == NULL) return NULL;
    m->payload_ = new (std::nothrow) uint8_t[size];
    if (m->payload_ == NULL) { delete m; return NULL; }
    m->type_ = type;
    m->size_ = size;
    return m;
}

Message* Message::Response(uint16_t requestType, uint16_t status)
{
    Message* m = Allocate(MSG_RESPONSE, 4);
    if (m == NULL) return NULL;
    PutU16BE(m->payload_, requestType);
    PutU16BE(m->payload_ + 2, status);
    return m;
}

Message* Message::Deliver(const char* group, uint64_t id, const void* data, uint32_t size)
{
    uint8_t name[1 + MAX_NAME_LENGTH];
    size_t n = PutString(name, group);
    if (n == 0 || size > MAX_MESSAGE_SIZE) return NULL;
    Message* m = Allocate(MSG_DELIVER, (uint32_t)(n + 8 + size));
    if (m == NULL) return NULL;
    memcpy(m->payload_, name, n);
    PutU64BE(m->payload_ + n, id);
    memcpy(m->payload_ + n + 8, data, size);
    memcpy(m->group_, group, n - 1);
    m->group_[n - 1] = '\0';
    m->id_ = id;
    return m;
}

Message* Message::Missed(const char* group, uint64_t first, uint64_t last)
{
    uint8_t name[1 + MAX_NAME_LENGTH];
    size_t n = PutString(name, group);
    if (n == 0) return NULL;
    Message* m = Allocate(MSG_MISSED_NOTICE, (uint32_t)(n + 16));
    if (m == NULL) return NULL;
    memcpy(m->payload_, name, n);
    PutU64BE(m->payload_ + n, first);
    PutU64BE(m->payload_ + n + 8, last);
    memcpy(m->group_, group, n - 1);
    m->group_[n - 1] = '\0';
    m->first_ = first;
    m->id_ = last;
    return m;
}

void Message::AddRef() { InterlockedIncrement(&refs_); }

void Message::Release()
{
    if (InterlockedDecrement(&refs_) == 0) delete this;
}

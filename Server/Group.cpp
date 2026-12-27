/**
 * @file Group.cpp
 */
#include "Group.h"
#include <new>
#include <string.h>

Group::Group(const char* name, size_t capacity) : buffer_(capacity), nextId_(FIRST_MESSAGE_ID)
{
    strncpy(name_, name, MAX_NAME_LENGTH);
    name_[MAX_NAME_LENGTH] = '\0';
}

Group::~Group()
{
    Message* m = NULL;
    while (buffer_.PopFront(&m)) m->Release();
    members_.ForEach([](const char*, Member* member) { delete member; });
}

void Group::Join(const char* client, Session* session)
{
    LockGuard guard(lock_);
    uint16_t status = STATUS_OK;
    if (members_.Get(client) != NULL) status = STATUS_ALREADY_MEMBER;
    else
    {
        Member* member = new (std::nothrow) Member{ nextId_, 0, 0, session };
        if (member == NULL || !members_.Put(client, member)) { delete member; status = STATUS_SERVER_ERROR; }
    }
    session->PushOwned(Message::Response(MSG_JOIN, status));
}

bool Group::Leave(const char* client)
{
    LockGuard guard(lock_);
    Member* member = NULL;
    if (!members_.Remove(client, &member)) return false;
    delete member;
    Trim();
    return true;
}

bool Group::IsMember(const char* client)
{
    LockGuard guard(lock_);
    return members_.Get(client) != NULL;
}

void Group::Publish(const void* data, uint32_t size)
{
    LockGuard guard(lock_);
    if (members_.Size() == 0) { ++nextId_; return; } /* nema kome: ne cuva se */
    Message* message = Message::Deliver(name_, nextId_, data, size);
    if (message == NULL) return;
    if (buffer_.IsFull()) DropOldest();
    buffer_.PushBack(message); /* bafer preuzima referencu */
    ++nextId_;
    members_.ForEach([message](const char*, Member* m) {
        if (m->session != NULL) m->session->Push(message);
    });
}

void Group::DropOldest()
{
    uint64_t oldest = Oldest();
    members_.ForEach([this, oldest](const char*, Member* m) {
        if (m->next > oldest) return;
        if (m->missedFirst == 0) m->missedFirst = oldest;
        m->missedLast = oldest;
        m->next = oldest + 1;
        /* ako je poruka vec poslata, obavestenja nema; ACK brise zabelezeni opseg */
        if (m->session != NULL) m->session->ReplaceWithNotice(name_, oldest);
    });
    Message* message = NULL;
    if (buffer_.PopFront(&message)) message->Release();
}

void Group::Trim()
{
    uint64_t lowest = nextId_;
    members_.ForEach([&lowest](const char*, Member* m) { if (m->next < lowest) lowest = m->next; });
    while (!buffer_.IsEmpty() && Oldest() < lowest)
    {
        Message* message = NULL;
        buffer_.PopFront(&message);
        message->Release();
    }
}

void Group::Ack(const char* client, uint64_t id)
{
    LockGuard guard(lock_);
    Member** found = members_.Get(client);
    if (found == NULL || id >= nextId_) return;
    Member* m = *found;
    if (m->missedFirst != 0 && id >= m->missedFirst)
    {
        if (id >= m->missedLast) m->missedFirst = m->missedLast = 0;
        else m->missedFirst = id + 1;
    }
    if (id < m->next) return;
    bool wasOldest = m->next <= Oldest(); /* samo tada se minimum moze pomeriti */
    m->next = id + 1;
    if (wasOldest) Trim();
}

void Group::Attach(const char* client, Session* session)
{
    LockGuard guard(lock_);
    Member** found = members_.Get(client);
    if (found == NULL) return;
    Member* m = *found;
    if (m->missedFirst != 0)
        session->PushOwned(Message::Missed(name_, m->missedFirst, m->missedLast));
    for (size_t i = 0; i < buffer_.Size(); ++i)
        if (Oldest() + i >= m->next) session->Push(*buffer_.At(i));
    m->session = session;
}

void Group::Detach(const char* client, const Session* session)
{
    LockGuard guard(lock_);
    Member** found = members_.Get(client);
    if (found != NULL && (*found)->session == session) (*found)->session = NULL;
}

size_t Group::Buffered()
{
    LockGuard guard(lock_);
    return buffer_.Size();
}

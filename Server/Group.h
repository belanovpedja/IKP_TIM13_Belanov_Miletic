/**
 * @file Group.h
 * @brief Grupa: clanovi i kruzni bafer od M poruka, sve pod GroupLock-om.
 *
 * Bafer sadrzi poruke sa ID-jevima [nextId - Size, nextId).
 */
#pragma once

#include "CircularBuffer.h"
#include "Common.h"
#include "HashMap.h"
#include "Message.h"
#include "Session.h"
#include "Sync.h"

/** @brief MembershipInfo. */
struct Member
{
    uint64_t next;        /**< ID sledece poruke koju clan treba da potvrdi */
    uint64_t missedFirst; /**< 0 = nista nije propusteno */
    uint64_t missedLast;
    Session* session;     /**< NULL dok je diskonektovan (bez reference) */
};

class Group
{
public:
    Group(const char* name, size_t capacity);
    ~Group();
    Group(const Group&) = delete;
    Group& operator=(const Group&) = delete;

    bool IsValid() const { return buffer_.IsValid(); }
    /** @brief Uclanjuje i salje odgovor na Join pre ijedne poruke grupe. */
    void Join(const char* client, Session* session);
    bool Leave(const char* client);
    bool IsMember(const char* client);
    /** @brief Upisuje poruku u bafer i salje je povezanim clanovima (poziva TOZ). */
    void Publish(const void* data, uint32_t size);
    void Ack(const char* client, uint64_t id);
    /** @brief Ponovno povezivanje: obavestenje, pa propustene poruke, pa status povezan. */
    void Attach(const char* client, Session* session);
    void Detach(const char* client, const Session* session);
    size_t Buffered();

private:
    uint64_t Oldest() const { return nextId_ - buffer_.Size(); }
    void DropOldest();
    void Trim();

    char name_[MAX_NAME_LENGTH + 1];
    CriticalSection lock_;
    CircularBuffer<Message*> buffer_;
    HashMap<Member*> members_;
    uint64_t nextId_;
};

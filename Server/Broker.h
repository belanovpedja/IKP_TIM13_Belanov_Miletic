/**
 * @file Broker.h
 * @brief Registar klijenata i grupa i logika zahteva (bez mreze).
 *
 * Redosled zakljucavanja: ClientsLock -> GroupsLock -> GroupLock -> ClientQueueLock.
 */
#pragma once

#include "Group.h"

class Broker
{
public:
    explicit Broker(size_t groupCapacity) : capacity_(groupCapacity) {}
    ~Broker();

    /** @brief Odgovor OK stavlja u red pre propustenih poruka. Greske vraca pozivaocu. */
    Status Connect(Session* session, const char* name);
    /** @brief Disconnect i pad veze; clanstva ostaju. */
    void Disconnect(Session* session);
    void Join(Session* session, const char* group);
    Status Leave(Session* session, const char* group);
    /** @brief Grupa ili NULL. Grupe se ne brisu dok Broker postoji. */
    Group* Find(const char* group);

private:
    struct Client { Session* session; }; /**< ClientInfo; NULL = diskonektovan */

    size_t capacity_;
    CriticalSection clientsLock_;
    CriticalSection groupsLock_;
    HashMap<Client*> clients_;
    HashMap<Group*> groups_;
};

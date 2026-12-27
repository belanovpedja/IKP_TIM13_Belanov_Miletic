/**
 * @file Broker.cpp
 */
#include "Broker.h"
#include <new>
#include <string.h>

Broker::~Broker()
{
    groups_.ForEach([](const char*, Group* g) { delete g; });
    clients_.ForEach([](const char*, Client* c) {
        if (c->session != NULL) c->session->Release();
        delete c;
    });
}

Status Broker::Connect(Session* session, const char* name)
{
    LockGuard guard(clientsLock_);
    Client** found = clients_.Get(name);
    Client* client = found != NULL ? *found : NULL;
    if (client == NULL)
    {
        client = new (std::nothrow) Client{ NULL };
        if (client == NULL || !clients_.Put(name, client)) { delete client; return STATUS_SERVER_ERROR; }
    }
    if (client->session != NULL) return STATUS_NAME_IN_USE;

    strncpy(session->name, name, MAX_NAME_LENGTH);
    session->name[MAX_NAME_LENGTH] = '\0';
    session->AddRef();
    client->session = session;
    session->PushOwned(Message::Response(MSG_CONNECT, STATUS_OK));

    LockGuard groupsGuard(groupsLock_);
    groups_.ForEach([session](const char*, Group* g) { g->Attach(session->name, session); });
    return STATUS_OK;
}

void Broker::Disconnect(Session* session)
{
    if (session->name[0] != '\0')
    {
        LockGuard guard(clientsLock_);
        Client** found = clients_.Get(session->name);
        if (found != NULL && (*found)->session == session)
        {
            {
                LockGuard groupsGuard(groupsLock_);
                groups_.ForEach([session](const char*, Group* g) { g->Detach(session->name, session); });
            }
            (*found)->session = NULL;
            session->Release();
        }
    }
    session->Close();
}

void Broker::Join(Session* session, const char* name)
{
    Group* group = NULL;
    {
        LockGuard guard(groupsLock_);
        Group** found = groups_.Get(name);
        if (found != NULL) group = *found;
        else
        {
            group = new (std::nothrow) Group(name, capacity_);
            if (group != NULL && (!group->IsValid() || !groups_.Put(name, group)))
            {
                delete group;
                group = NULL;
            }
        }
    }
    if (group == NULL) session->PushOwned(Message::Response(MSG_JOIN, STATUS_SERVER_ERROR));
    else group->Join(session->name, session);
}

Status Broker::Leave(Session* session, const char* name)
{
    Group* group = Find(name);
    return group != NULL && group->Leave(session->name) ? STATUS_OK : STATUS_NOT_MEMBER;
}

Group* Broker::Find(const char* name)
{
    LockGuard guard(groupsLock_);
    Group** found = groups_.Get(name);
    return found != NULL ? *found : NULL;
}

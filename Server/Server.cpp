/**
 * @file Server.cpp
 */
#include "Server.h"
#include "Endian.h"
#include "Net.h"
#include <new>
#include <stdio.h>
#include <string.h>

static const size_t REQUEST_QUEUE_CAPACITY = 1024;

Server::Server(size_t groupCapacity)
    : broker_(groupCapacity), requests_(REQUEST_QUEUE_CAPACITY), listener_(INVALID_SOCKET), acceptThread_(NULL)
{
}

bool Server::Start(uint16_t port)
{
    if (!requests_.IsValid() || !sender_.Start()) return false;
    listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener_ == INVALID_SOCKET) return false;
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(listener_, (sockaddr*)&address, sizeof(address)) != 0 || listen(listener_, SOMAXCONN) != 0)
        return false;

    HANDLE dispatcher = CreateThread(NULL, 0, DispatchThread, this, 0, NULL);
    if (dispatcher == NULL) return false;
    CloseHandle(dispatcher);
    acceptThread_ = CreateThread(NULL, 0, AcceptThread, this, 0, NULL);
    return acceptThread_ != NULL;
}

void Server::Wait() { WaitForSingleObject(acceptThread_, INFINITE); }

DWORD WINAPI Server::AcceptThread(LPVOID parameter)
{
    Server* self = static_cast<Server*>(parameter);
    for (;;)
    {
        SOCKET socket = accept(self->listener_, NULL, NULL);
        if (socket == INVALID_SOCKET)
        {
            if (WSAGetLastError() == WSAECONNRESET) continue;
            printf("accept greska: %d\n", WSAGetLastError());
            return 1;
        }
        SetNoDelay(socket);
        Session* session = new (std::nothrow) Session(socket, ThreadPool::Ready, &self->sender_);
        if (session == NULL) { closesocket(socket); continue; }
        Connection* connection = new (std::nothrow) Connection{ self, session };
        HANDLE thread = connection ? CreateThread(NULL, 0, ClientThread, connection, 0, NULL) : NULL;
        if (thread == NULL) { delete connection; session->Release(); continue; }
        CloseHandle(thread);
    }
}

DWORD WINAPI Server::ClientThread(LPVOID parameter)
{
    Connection* connection = static_cast<Connection*>(parameter);
    connection->server->Serve(connection->session);
    delete connection;
    return 0;
}

void Server::Serve(Session* session)
{
    uint8_t payload[MAX_PAYLOAD_SIZE];
    FrameHeader header;
    while (RecvFrame(session->Socket(), &header, payload, sizeof(payload)) == NET_OK &&
           header.type != MSG_DISCONNECT)
        Handle(session, header, payload);
    broker_.Disconnect(session);
    session->Shutdown();
    session->Release();
}

void Server::Handle(Session* session, const FrameHeader& header, const uint8_t* payload)
{
    char name[MAX_NAME_LENGTH + 1];
    size_t used = GetString(payload, header.size, name); /* svi zahtevi pocinju imenom */
    size_t rest = header.size - used;
    bool connected = session->name[0] != '\0';
    Status status = STATUS_OK;

    if (header.type < MSG_CONNECT || header.type > MSG_ACK) status = STATUS_INVALID_REQUEST;
    else if (header.type != MSG_CONNECT && !connected) status = STATUS_NOT_CONNECTED;
    else if (used == 0) status = STATUS_INVALID_REQUEST;
    else if (header.type == MSG_CONNECT)
    {
        if (connected) status = STATUS_ALREADY_CONNECTED;
        else if (rest != 0) status = STATUS_INVALID_REQUEST;
        else if ((status = broker_.Connect(session, name)) == STATUS_OK) return; /* odgovor je vec u redu */
    }
    else if (header.type == MSG_JOIN)
    {
        if (rest == 0) { broker_.Join(session, name); return; }
        status = STATUS_INVALID_REQUEST;
    }
    else if (header.type == MSG_LEAVE)
        status = rest == 0 ? broker_.Leave(session, name) : STATUS_INVALID_REQUEST;
    else if (header.type == MSG_ACK)
    {
        if (rest == 8)
        {
            Group* group = broker_.Find(name);
            if (group != NULL) group->Ack(session->name, GetU64BE(payload + used));
            return; /* ACK nema odgovor */
        }
        status = STATUS_INVALID_REQUEST;
    }
    else /* MSG_SEND_MESSAGE */
    {
        Group* group = broker_.Find(name);
        uint8_t* data = NULL;
        if (rest == 0 || rest > MAX_MESSAGE_SIZE) status = STATUS_MESSAGE_TOO_LARGE;
        else if (group == NULL || !group->IsMember(session->name)) status = STATUS_NOT_MEMBER;
        else if ((data = new (std::nothrow) uint8_t[rest]) == NULL) status = STATUS_SERVER_ERROR;
        else
        {
            memcpy(data, payload + used, rest);
            /* OK ide u red pre zahteva, da stigne pre sopstvene isporuke */
            session->PushOwned(Message::Response(header.type, STATUS_OK));
            SendRequest request = { group, data, (uint32_t)rest };
            if (!requests_.Push(request)) delete[] data;
            return;
        }
    }
    session->PushOwned(Message::Response(header.type, (uint16_t)status));
}

DWORD WINAPI Server::DispatchThread(LPVOID parameter)
{
    Server* self = static_cast<Server*>(parameter);
    SendRequest request;
    while (self->requests_.Pop(&request))
    {
        request.group->Publish(request.data, request.size);
        delete[] request.data;
    }
    return 0;
}

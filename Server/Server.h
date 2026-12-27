/**
 * @file Server.h
 * @brief Mrezni deo servera: TA nit, TK niti i TOZ.
 *
 * Uredno gasenje (Stop) jos nije uradjeno.
 */
#pragma once

#include "Broker.h"
#include "RequestQueue.h"
#include "TempSender.h"

class Server
{
public:
    explicit Server(size_t groupCapacity);

    /** @brief Otvara port i pokrece TOZ, sender i TA nit. Pre toga NetStartup(). */
    bool Start(uint16_t port);
    /** @brief Blokira dok TA nit radi. */
    void Wait();

private:
    struct Connection { Server* server; Session* session; };

    static DWORD WINAPI AcceptThread(LPVOID self);     /* TA */
    static DWORD WINAPI ClientThread(LPVOID connection); /* TK */
    static DWORD WINAPI DispatchThread(LPVOID self);   /* TOZ */

    void Serve(Session* session);
    void Handle(Session* session, const FrameHeader& header, const uint8_t* payload);

    Broker broker_;
    RequestQueue requests_;
    TempSender sender_;
    SOCKET listener_;
    HANDLE acceptThread_;
};

/**
 * @file Session.h
 * @brief Jedna TCP veza klijenta i njen izlazni red (interfejs za Thread Pool).
 *
 * UGOVOR ZA THREAD POOL:
 *  - Kada red dobije posao, poziva se ReadyCallback(session) i to JEDNOM, dok se posao
 *    ne potrosi. Callback samo predaje sesiju niti koja salje (ne salje sam, jer se
 *    moze pozvati pod GroupLock-om). Sesija je tada vec AddRef-ovana.
 *  - Nit koja salje zove Next() dok ne vrati NULL: za svaku poruku SendFrame na
 *    Socket(), pa Message::Release(). Posle NULL zove session->Release().
 *  - Ako slanje ne uspe, zove Shutdown() i nastavlja da prazni red.
 * Time na jednom socketu u svakom trenutku salje najvise jedna nit.
 */
#pragma once

#include "Common.h"
#include "Message.h"
#include "Queue.h"
#include "Sync.h"

class Session;
class ThreadPool;
typedef void (*ReadyCallback)(Session* session, void* context);

class Session
{
public:
    /** @brief Preuzima socket; brojac je 1. */
    Session(SOCKET socket, ReadyCallback ready, void* context);

    void AddRef();
    void Release(); /**< poslednji Release zatvara socket */

    /** @brief Dodaje poruku u red (uzima svoju referencu). NULL se ignorise. */
    void Push(Message* message);
    /** @brief Push i odmah pusta referencu pozivaoca (za tek napravljene poruke). */
    void PushOwned(Message* message);
    /** @brief Sledeca poruka (pozivalac je oslobada) ili NULL. */
    Message* Next();
    /**
     * @brief Ako isporuka (group, id) jos ceka u redu, menja je obavestenjem o propustanju.
     * Ako u redu vec ceka obavestenje za grupu koje se zavrsava sa id - 1, ono se prosiruje,
     * pa red sporog klijenta ne raste sa svakim prelivanjem.
     */
    void ReplaceWithNotice(const char* group, uint64_t id);
    /** @brief Prazni red i odbija nove poruke. */
    void Close();
    /** @brief Prekida vezu (budi blokirane recv/send). */
    void Shutdown();
    SOCKET Socket() const { return socket_; }

    char name[MAX_NAME_LENGTH + 1]; /**< prazno dok Connect ne uspe */

private:
    friend class ThreadPool;

    ~Session();

    volatile LONG refs_;
    SOCKET socket_;
    ReadyCallback ready_;
    void* context_;
    CriticalSection lock_; /* ClientQueueLock: poslednji u redosledu zakljucavanja */
    Queue<Message*> queue_;
    Session* readyNext_; /* intruzivni link u ThreadPool redu; ne alocira pri slanju */
    bool scheduled_;
    bool closed_;
};

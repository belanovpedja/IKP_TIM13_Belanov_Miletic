/**
 * @file test_server.cpp
 * @brief Unit testovi: Message, Clients/Groups (Broker) i RequestQueue, bez mreze.
 *
 * Session se pravi sa INVALID_SOCKET, a test sam prazni izlazni red umesto Thread Pool-a.
 */
#include "TestFramework.h"
#include "Broker.h"
#include "Endian.h"
#include "Net.h"
#include "RequestQueue.h"
#include <string.h>

namespace
{
struct Frame
{
    uint16_t type;
    uint16_t request, status; /* MSG_RESPONSE */
    uint64_t first, last;     /* DELIVER: first == messageId */
};

struct Fake
{
    Session* session;
    int scheduled;
    Frame frames[64];
    size_t count;

    Fake() : scheduled(0), count(0) { session = new Session(INVALID_SOCKET, Ready, this); }
    ~Fake()
    {
        Drain();
        session->Release();
    }
    static void Ready(Session*, void* context) { ++static_cast<Fake*>(context)->scheduled; }

    /** Radi sto i nit za slanje: cita red do kraja i pusta referencu zakazivanja. */
    void Drain()
    {
        count = 0;
        while (scheduled > 0)
        {
            while (Message* m = session->Next())
            {
                if (count < 64)
                {
                    Frame f = {};
                    f.type = m->Type();
                    if (f.type == MSG_RESPONSE)
                    {
                        f.request = GetU16BE(m->Payload());
                        f.status = GetU16BE(m->Payload() + 2);
                    }
                    else
                    {
                        char group[MAX_NAME_LENGTH + 1];
                        size_t used = GetString(m->Payload(), m->Size(), group);
                        f.first = GetU64BE(m->Payload() + used);
                        f.last = f.type == MSG_MISSED_NOTICE ? GetU64BE(m->Payload() + used + 8) : f.first;
                    }
                    frames[count++] = f;
                }
                m->Release();
            }
            --scheduled;
            session->Release();
        }
    }

    bool Is(size_t i, uint16_t type, uint64_t first, uint64_t last) const
    {
        return i < count && frames[i].type == type && frames[i].first == first && frames[i].last == last;
    }
    bool IsResponse(size_t i, uint16_t request, uint16_t status) const
    {
        return i < count && frames[i].type == MSG_RESPONSE && frames[i].request == request && frames[i].status == status;
    }
};

void Publish(Broker& broker, const char* group, int n)
{
    for (int i = 0; i < n; ++i) broker.Find(group)->Publish("x", 1);
}

struct PushArgs { RequestQueue* queue; uint32_t size; };

DWORD WINAPI PushThread(LPVOID parameter)
{
    PushArgs* args = static_cast<PushArgs*>(parameter);
    SendRequest request = { NULL, NULL, args->size };
    args->queue->Push(request);
    return 0;
}
}

TEST(message_formati_okvira)
{
    Message* m = Message::Deliver("grupa", 7, "abc", 3);
    REQUIRE(m != NULL);
    CHECK(m->Type() == MSG_DELIVER && m->Id() == 7 && strcmp(m->Group(), "grupa") == 0);
    CHECK(m->Size() == 1 + 5 + 8 + 3);
    CHECK(m->Payload()[0] == 5 && GetU64BE(m->Payload() + 6) == 7);
    CHECK(memcmp(m->Payload() + 14, "abc", 3) == 0);
    m->Release();

    Message* missed = Message::Missed("g", 2, 9);
    REQUIRE(missed != NULL);
    CHECK(missed->Size() == 1 + 1 + 16);
    CHECK(GetU64BE(missed->Payload() + 2) == 2 && GetU64BE(missed->Payload() + 10) == 9);
    missed->Release();

    static uint8_t big[MAX_MESSAGE_SIZE + 1];
    CHECK(Message::Deliver("g", 1, big, sizeof(big)) == NULL);
    CHECK(Message::Deliver("", 1, "a", 1) == NULL);
}

TEST(message_deljen_izmedju_redova)
{
    Fake a, b;
    Message* m = Message::Deliver("g", 1, "a", 1);
    REQUIRE(m != NULL);
    a.session->Push(m);
    b.session->Push(m);
    m->Release(); /* redovi i dalje drze poruku */
    a.Drain();
    b.Drain();
    CHECK(a.count == 1 && a.Is(0, MSG_DELIVER, 1, 1));
    CHECK(b.count == 1 && b.Is(0, MSG_DELIVER, 1, 1));
}

TEST(clients_duplo_ime_i_ponovno_povezivanje)
{
    Fake a, b;
    Broker broker(8);
    CHECK(broker.Connect(a.session, "pera") == STATUS_OK);
    CHECK(broker.Connect(b.session, "pera") == STATUS_NAME_IN_USE);
    broker.Disconnect(a.session);
    CHECK(broker.Connect(b.session, "pera") == STATUS_OK);
    broker.Disconnect(a.session); /* zakasneli Disconnect stare veze ne sme da dira novu */
    Fake c;
    CHECK(broker.Connect(c.session, "pera") == STATUS_NAME_IN_USE);
    broker.Disconnect(b.session);
}

TEST(groups_join_leave_i_nov_clan)
{
    Fake a, b;
    Broker broker(8);
    broker.Connect(a.session, "a");
    broker.Connect(b.session, "b");
    broker.Join(a.session, "g");
    a.Drain();
    CHECK(a.IsResponse(1, MSG_JOIN, STATUS_OK));
    Publish(broker, "g", 2);
    broker.Join(b.session, "g");
    broker.Join(b.session, "g");
    Publish(broker, "g", 1);
    b.Drain();
    CHECK(b.count == 4); /* Connect, Join OK, Join ALREADY_MEMBER, poruka 3 */
    CHECK(b.IsResponse(2, MSG_JOIN, STATUS_ALREADY_MEMBER));
    CHECK(b.Is(3, MSG_DELIVER, 3, 3));
    CHECK(broker.Leave(b.session, "g") == STATUS_OK);
    CHECK(broker.Leave(b.session, "g") == STATUS_NOT_MEMBER);
    CHECK(broker.Leave(b.session, "nema") == STATUS_NOT_MEMBER);
    broker.Disconnect(a.session);
    broker.Disconnect(b.session);
}

TEST(groups_brisanje_po_minimalnom_ack)
{
    Fake a, b;
    Broker broker(8);
    broker.Connect(a.session, "a");
    broker.Connect(b.session, "b");
    broker.Join(a.session, "g");
    broker.Join(b.session, "g");
    Publish(broker, "g", 3);
    Group* g = broker.Find("g");
    REQUIRE(g != NULL);
    g->Ack("a", 3);
    CHECK(g->Buffered() == 3); /* b jos nista nije potvrdio */
    g->Ack("b", 2);
    CHECK(g->Buffered() == 1);
    g->Ack("b", 1); /* stari ACK ne vraca nextMessageId */
    g->Ack("b", 99); /* ID koji ne postoji se ignorise */
    CHECK(g->Buffered() == 1);
    CHECK(broker.Leave(b.session, "g") == STATUS_OK); /* Leave oslobadja poslednju */
    CHECK(g->Buffered() == 0);
    broker.Disconnect(a.session);
    broker.Disconnect(b.session);
}

TEST(groups_prelivanje_dok_je_diskonektovan)
{
    Fake a, again;
    Broker broker(3);
    broker.Connect(a.session, "a");
    broker.Join(a.session, "g");
    broker.Disconnect(a.session);
    Publish(broker, "g", 5);
    CHECK(broker.Connect(again.session, "a") == STATUS_OK);
    again.Drain();
    CHECK(again.count == 5);
    CHECK(again.IsResponse(0, MSG_CONNECT, STATUS_OK));
    CHECK(again.Is(1, MSG_MISSED_NOTICE, 1, 2)); /* dva prelivanja, jedan opseg */
    CHECK(again.Is(2, MSG_DELIVER, 3, 3) && again.Is(3, MSG_DELIVER, 4, 4) && again.Is(4, MSG_DELIVER, 5, 5));
    broker.Disconnect(again.session);
}

TEST(groups_prelivanje_sporog_povezanog_clana)
{
    Fake a;
    Broker broker(3);
    broker.Connect(a.session, "a");
    broker.Join(a.session, "g");
    Publish(broker, "g", 5); /* red se ne prazni */
    a.Drain();
    CHECK(a.count == 6);
    CHECK(a.Is(2, MSG_MISSED_NOTICE, 1, 2)); /* susedna obavestenja su spojena */
    CHECK(a.Is(3, MSG_DELIVER, 3, 3) && a.Is(5, MSG_DELIVER, 5, 5));
    broker.Disconnect(a.session);
}

TEST(groups_neackovane_stizu_ponovo_i_prazna_grupa)
{
    Fake a, again, b;
    Broker broker(8);
    broker.Connect(a.session, "a");
    broker.Join(a.session, "g");
    Publish(broker, "g", 2);
    broker.Find("g")->Ack("a", 1);
    broker.Disconnect(a.session);
    broker.Connect(again.session, "a");
    again.Drain();
    CHECK(again.count == 2 && again.Is(1, MSG_DELIVER, 2, 2));
    broker.Leave(again.session, "g");
    Publish(broker, "g", 1); /* nema clanova: ID 3 se trosi, poruka se ne cuva */
    CHECK(broker.Find("g")->Buffered() == 0);
    broker.Connect(b.session, "b");
    broker.Join(b.session, "g");
    Publish(broker, "g", 1);
    b.Drain();
    CHECK(b.count == 3 && b.Is(2, MSG_DELIVER, 4, 4));
    broker.Disconnect(again.session);
    broker.Disconnect(b.session);
}

TEST(requestqueue_fifo_i_blokiranje_kad_je_pun)
{
    RequestQueue queue(2);
    REQUIRE(queue.IsValid());
    SendRequest request = { NULL, NULL, 1 };
    queue.Push(request);
    request.size = 2;
    queue.Push(request);

    PushArgs args = { &queue, 3 };
    HANDLE thread = CreateThread(NULL, 0, PushThread, &args, 0, NULL);
    REQUIRE(thread != NULL);
    CHECK(WaitForSingleObject(thread, 100) == WAIT_TIMEOUT);
    for (uint32_t expected = 1; expected <= 3; ++expected)
    {
        CHECK(queue.Pop(&request));
        CHECK(request.size == expected);
    }
    CHECK(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
    CloseHandle(thread);
}

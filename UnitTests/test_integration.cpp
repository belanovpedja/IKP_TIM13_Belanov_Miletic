/**
 * @file test_integration.cpp
 * @brief Funkcionalni testovi preko TCP-a: Net okviri, ivicni slucajevi servera i ClientLib.
 *
 * Server.exe (iz istog foldera) se pokrece kao poseban proces i gasi posle testa.
 */
#include "TestFramework.h"
#include "ClientLib.h"
#include "Endian.h"
#include "Net.h"
#include "Sync.h"
#include <string.h>

namespace
{
struct ServerProcess
{
    PROCESS_INFORMATION process;
    int port;
    bool ok;

    ServerProcess(int p, int capacity) : process(), port(p), ok(false)
    {
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        *strrchr(path, '\\') = '\0';
        char command[MAX_PATH + 64];
        sprintf_s(command, "\"%s\\Server.exe\" %d %d", path, port, capacity);
        STARTUPINFOA startup = { sizeof(startup) };
        if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) return;
        /* Ako je port zauzet, server izadje i test ne sme da prica sa tudjim procesom. */
        ok = WaitForSingleObject(process.hProcess, 500) == WAIT_TIMEOUT;
    }
    ~ServerProcess()
    {
        if (process.hProcess == NULL) return;
        TerminateProcess(process.hProcess, 0);
        WaitForSingleObject(process.hProcess, 5000);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
};

struct Frame
{
    FrameHeader header;
    uint8_t payload[MAX_PAYLOAD_SIZE];

    uint16_t Status() const { return GetU16BE(payload + 2); }
    uint64_t Number(int i) const { return GetU64BE(payload + 1 + payload[0] + 8 * i); }
};

SOCKET Dial(int port, int receiveBuffer = 0)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (receiveBuffer > 0) setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char*)&receiveBuffer, sizeof(receiveBuffer));
    DWORD timeout = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons((uint16_t)port);
    if (connect(s, (sockaddr*)&address, sizeof(address)) != 0) { closesocket(s); return INVALID_SOCKET; }
    SetNoDelay(s);
    return s;
}

bool Receive(SOCKET s, Frame& f) { return RecvFrame(s, &f.header, f.payload, sizeof(f.payload)) == NET_OK; }

bool SendNamed(SOCKET s, uint16_t type, const char* name, const void* data = NULL, uint32_t size = 0)
{
    uint8_t payload[1 + MAX_NAME_LENGTH + MAX_MESSAGE_SIZE];
    size_t n = PutString(payload, name);
    if (size > 0) memcpy(payload + n, data, size);
    return SendFrame(s, type, payload, (uint32_t)n + size) == NET_OK;
}

void Ack(SOCKET s, const Frame& delivery)
{
    char group[MAX_NAME_LENGTH + 1];
    GetString(delivery.payload, delivery.header.size, group);
    uint8_t id[8];
    PutU64BE(id, delivery.Number(0));
    SendNamed(s, MSG_ACK, group, id, sizeof(id));
}

/** Salje zahtev i cita do odgovora; isporuke koje stignu pre njega potvrdjuje. Vraca status ili -1. */
int Request(SOCKET s, uint16_t type, const char* name, const void* data = NULL, uint32_t size = 0)
{
    static Frame f;
    if (!SendNamed(s, type, name, data, size)) return -1;
    while (Receive(s, f))
    {
        if (f.header.type == MSG_RESPONSE) return f.Status();
        if (f.header.type == MSG_DELIVER) Ack(s, f);
    }
    return -1;
}

/** Server obradjuje prekid veze asinhrono, pa se Connect ponavlja dok je ime zauzeto. */
SOCKET Login(int port, const char* name)
{
    for (int attempt = 0; attempt < 100; ++attempt)
    {
        SOCKET s = Dial(port);
        if (s == INVALID_SOCKET) return s;
        int status = Request(s, MSG_CONNECT, name);
        if (status == STATUS_OK) return s;
        closesocket(s);
        if (status != STATUS_NAME_IN_USE) break;
        Sleep(20);
    }
    return INVALID_SOCKET;
}

struct Inbox
{
    Inbox() : arrived(false), count(0), last(0), missed(0) {}
    Event arrived;
    volatile LONG count;
    uint64_t last;
    volatile LONG missed;

    static void OnEvent(uint16_t type, const char*, uint64_t, uint64_t id, const void*, size_t, void* context)
    {
        Inbox* self = static_cast<Inbox*>(context);
        if (type == MSG_MISSED_NOTICE) InterlockedIncrement(&self->missed);
        else { self->last = id; InterlockedIncrement(&self->count); }
        self->arrived.Set();
    }
    bool WaitFor(LONG n)
    {
        while (count < n) if (!arrived.Wait(5000)) return false;
        return true;
    }
};
}

TEST(net_okviri_preko_soketa)
{
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(bind(listener, (sockaddr*)&address, sizeof(address)) == 0 && listen(listener, 1) == 0);
    int length = sizeof(address);
    getsockname(listener, (sockaddr*)&address, &length);
    SOCKET client = Dial(ntohs(address.sin_port));
    SOCKET peer = accept(listener, NULL, NULL);
    REQUIRE(client != INVALID_SOCKET && peer != INVALID_SOCKET);

    static Frame f;
    CHECK(SendFrame(client, MSG_JOIN, "\x01g", 2) == NET_OK);
    CHECK(Receive(peer, f) && f.header.type == MSG_JOIN && f.header.size == 2);

    uint8_t huge[FRAME_HEADER_SIZE] = { 0, 4, 0xFF, 0xFF, 0xFF, 0xFF };
    SendAll(client, huge, sizeof(huge));
    CHECK(RecvFrame(peer, &f.header, f.payload, sizeof(f.payload)) == NET_TOO_LARGE);

    uint8_t truncated[FRAME_HEADER_SIZE + 1] = { 0, 2, 0, 0, 0, 10, 'x' };
    SendAll(client, truncated, sizeof(truncated));
    closesocket(client);
    CHECK(RecvFrame(peer, &f.header, f.payload, sizeof(f.payload)) == NET_ERROR);
    CHECK(RecvFrame(peer, &f.header, f.payload, sizeof(f.payload)) == NET_CLOSED);
    closesocket(peer);
    closesocket(listener);

    char name[MAX_NAME_LENGTH + 1];
    uint8_t bad[] = { 3, 'a', 0, 'b' };
    CHECK(GetString(bad, sizeof(bad), name) == 0); /* nula u imenu */
    CHECK(GetString(bad, 2, name) == 0);           /* skraceno */
}

TEST(server_greske_duplo_ime_i_pad_veze)
{
    ServerProcess server(27101, 8);
    REQUIRE(server.ok);
    static Frame f;

    SOCKET stranger = Dial(server.port);
    CHECK(Request(stranger, MSG_JOIN, "g") == STATUS_NOT_CONNECTED);
    CHECK(Request(stranger, 77, "g") == STATUS_INVALID_REQUEST);

    SOCKET a = Login(server.port, "a");
    REQUIRE(a != INVALID_SOCKET);
    CHECK(Request(stranger, MSG_CONNECT, "a") == STATUS_NAME_IN_USE);
    CHECK(Request(a, MSG_SEND_MESSAGE, "g", "x", 1) == STATUS_NOT_MEMBER);
    CHECK(Request(a, MSG_JOIN, "g") == STATUS_OK);
    CHECK(Request(a, MSG_SEND_MESSAGE, "g") == STATUS_MESSAGE_TOO_LARGE);

    uint8_t huge[FRAME_HEADER_SIZE] = { 0, 4, 0xFF, 0xFF, 0xFF, 0xFF };
    SendAll(stranger, huge, sizeof(huge));
    CHECK(!Receive(stranger, f)); /* server prekida vezu */
    closesocket(stranger);

    closesocket(a); /* bez Disconnect poruke */
    a = Login(server.port, "a");
    REQUIRE(a != INVALID_SOCKET);
    CHECK(Request(a, MSG_JOIN, "g") == STATUS_ALREADY_MEMBER); /* clanstvo je ostalo */
    closesocket(a);
}

TEST(server_10000_propustenih_posle_povezivanja)
{
    const int total = 10000;
    ServerProcess server(27102, DEFAULT_GROUP_CAPACITY);
    REQUIRE(server.ok);
    static Frame f;

    SOCKET receiver = Login(server.port, "receiver");
    SOCKET sender = Login(server.port, "sender");
    REQUIRE(receiver != INVALID_SOCKET && sender != INVALID_SOCKET);
    REQUIRE(Request(receiver, MSG_JOIN, "g") == STATUS_OK);
    REQUIRE(Request(sender, MSG_JOIN, "g") == STATUS_OK);
    closesocket(receiver);

    char data[100] = {};
    for (int i = 0; i < total; ++i)
        REQUIRE(Request(sender, MSG_SEND_MESSAGE, "g", data, sizeof(data)) == STATUS_OK);

    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    receiver = Login(server.port, "receiver");
    REQUIRE(receiver != INVALID_SOCKET);
    for (int i = 1; i <= total; ++i)
    {
        REQUIRE(Receive(receiver, f) && f.header.type == MSG_DELIVER);
        REQUIRE(f.Number(0) == (uint64_t)i);
        Ack(receiver, f);
    }
    QueryPerformanceCounter(&end);
    printf("    %d poruka od 100 B posle ponovnog povezivanja: %.0f ms\n",
        total, (end.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart);
    closesocket(receiver);
    closesocket(sender);
}

TEST_NO_LEAKCHECK(clientlib_slanje_ponovno_povezivanje_i_prelivanje)
{
    ServerProcess server(IKP_DEFAULT_PORT, 5);
    REQUIRE(server.ok);
    static Frame f;
    static Inbox inbox;
    char lib[] = "lib", group[] = "g", text[] = "abc";
    SetReceiveCallback(Inbox::OnEvent, &inbox);

    REQUIRE(Connect(lib));
    CHECK(Join(group));
    CHECK(!Join(group));
    SOCKET peer = Login(server.port, "peer");
    REQUIRE(peer != INVALID_SOCKET);
    CHECK(Request(peer, MSG_JOIN, "g") == STATUS_OK);

    CHECK(SendMessage(group, text, 3));
    CHECK(Receive(peer, f) && f.header.type == MSG_DELIVER);
    CHECK(inbox.WaitFor(1) && inbox.last == 1);

    Disconnect();
    CHECK(!SendMessage(group, text, 3));
    for (int i = 0; i < 8; ++i) CHECK(Request(peer, MSG_SEND_MESSAGE, "g", "x", 1) == STATUS_OK);
    Sleep(200); /* TOZ upisuje u bafer posle odgovora; test nema drugi signal */

    REQUIRE(Connect(lib));
    CHECK(inbox.WaitFor(6) && inbox.last == 9); /* poruke 5..9 */
    CHECK(inbox.missed >= 1);
    CHECK(Leave(group));
    CHECK(!Leave(group));
    Disconnect();
    SetReceiveCallback(NULL, NULL);
    closesocket(peer);
}

/* Stress test 2: ~60 s ciklusa "prekid, 10.000 poruka, ponovno povezivanje". */
TEST(stres_ponovno_povezivanje_10000)
{
    const int total = 10000;
    ServerProcess server(27104, DEFAULT_GROUP_CAPACITY);
    REQUIRE(server.ok);
    static Frame f;
    SOCKET sender = Login(server.port, "sender");
    SOCKET receiver = Login(server.port, "receiver");
    REQUIRE(sender != INVALID_SOCKET && receiver != INVALID_SOCKET);
    REQUIRE(Request(sender, MSG_JOIN, "g") == STATUS_OK);
    REQUIRE(Request(receiver, MSG_JOIN, "g") == STATUS_OK);

    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    char data[100] = {};
    uint64_t next = 1;
    int rounds = 0;
    double sum = 0, fastest = 1e12, slowest = 0;
    for (ULONGLONG begin = GetTickCount64(); GetTickCount64() - begin < 60000; ++rounds)
    {
        closesocket(receiver);
        for (int i = 0; i < total; ++i)
            REQUIRE(Request(sender, MSG_SEND_MESSAGE, "g", data, sizeof(data)) == STATUS_OK);
        QueryPerformanceCounter(&start);
        receiver = Login(server.port, "receiver");
        REQUIRE(receiver != INVALID_SOCKET);
        for (int i = 0; i < total; ++i, ++next)
        {
            REQUIRE(Receive(receiver, f) && f.header.type == MSG_DELIVER && f.Number(0) == next);
            Ack(receiver, f);
        }
        QueryPerformanceCounter(&end);
        double ms = (end.QuadPart - start.QuadPart) * 1000.0 / frequency.QuadPart;
        sum += ms;
        if (ms < fastest) fastest = ms;
        if (ms > slowest) slowest = ms;
        /* sender je clan grupe, pa i on mora da potvrdi svoje poruke: Request to radi usput */
    }
    printf("    ciklusa: %d, prijem %d poruka (ms): prosek %.0f, min %.0f, max %.0f\n",
        rounds, total, sum / rounds, fastest, slowest);
    closesocket(receiver);
    closesocket(sender);
}

/* Cetiri clana koja ne citaju zauzmu sva cetiri radnika u ThreadPool-u (blokirajuci send). */
TEST(poznat_spori_klijenti_blokiraju_thread_pool)
{
    ServerProcess server(27103, DEFAULT_GROUP_CAPACITY);
    REQUIRE(server.ok);
    SOCKET slow[4];
    for (int i = 0; i < 4; ++i)
    {
        char name[8];
        sprintf_s(name, "slow%d", i);
        slow[i] = Dial(server.port, 1024);
        REQUIRE(Request(slow[i], MSG_CONNECT, name) == STATUS_OK);
        REQUIRE(Request(slow[i], MSG_JOIN, "g") == STATUS_OK);
    }
    SOCKET sender = Login(server.port, "sender");
    REQUIRE(sender != INVALID_SOCKET);
    REQUIRE(Request(sender, MSG_JOIN, "g") == STATUS_OK);

    static char data[MAX_MESSAGE_SIZE];
    int sent = 0;
    while (sent < 4000 && Request(sender, MSG_SEND_MESSAGE, "g", data, sizeof(data)) == STATUS_OK) ++sent;
    if (sent < 4000) printf("    posiljalac ne dobija odgovor posle %d poruka\n", sent);
    CHECK(sent == 4000);
    closesocket(sender);
    for (int i = 0; i < 4; ++i) closesocket(slow[i]);
}

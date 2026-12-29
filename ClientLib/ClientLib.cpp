/**
 * @file ClientLib.cpp
 * @brief Sinhroni klijentski API i jedna nit za prijem server poruka.
 */
#include "ClientLib.h"
#include "Endian.h"
#include "HashMap.h"
#include "Net.h"
#include "Sync.h"
#include <new>
#include <string.h>

class ClientState
{
public:
    ClientState()
        : socket_(INVALID_SOCKET), receiver_(NULL), responseEvent_(false),
          connected_(false), receiveFailed_(false), netStarted_(false),
          expectedRequest_(0), responseReady_(false), responseStatus_(STATUS_SERVER_ERROR),
          callback_(NULL), callbackContext_(NULL)
    {
        name_[0] = '\0';
    }

    ~ClientState() { CloseConnection(false); }

    void SetCallback(ClientReceiveCallback callback, void* context)
    {
        LockGuard guard(stateLock_);
        callback_ = callback;
        callbackContext_ = context;
    }

    bool ConnectClient(char* name)
    {
        if (name == NULL) return false;
        LockGuard apiGuard(apiLock_);
        uint8_t payload[1 + MAX_NAME_LENGTH];
        size_t payloadSize = PutString(payload, name);
        if (payloadSize == 0 || !responseEvent_.IsValid()) return false;

        if (socket_ != INVALID_SOCKET) CloseConnection(false);
        if (!NetStartup()) return false;
        netStarted_ = true;

        SOCKET clientSocket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) { CloseConnection(false); return false; }

        sockaddr_in address = {};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(IKP_DEFAULT_PORT);
        if (connect(clientSocket, (sockaddr*)&address, sizeof(address)) == SOCKET_ERROR)
        {
            closesocket(clientSocket);
            CloseConnection(false);
            return false;
        }
        SetNoDelay(clientSocket);

        {
            LockGuard guard(stateLock_);
            socket_ = clientSocket;
            connected_ = false;
            receiveFailed_ = false;
            responseReady_ = false;
            expectedRequest_ = 0;
            if (strcmp(name_, name) != 0)
            {
                lastMessageIds_.Clear();
                strncpy(name_, name, MAX_NAME_LENGTH);
                name_[MAX_NAME_LENGTH] = '\0';
            }
        }

        receiver_ = CreateThread(NULL, 0, ReceiveThread, this, 0, NULL);
        if (receiver_ == NULL) { CloseConnection(false); return false; }

        if (!Request(MSG_CONNECT, payload, (uint32_t)payloadSize, true))
        {
            CloseConnection(false);
            return false;
        }
        return true;
    }

    bool JoinGroup(char* group) { return SendStringRequest(MSG_JOIN, group); }
    bool LeaveGroup(char* group) { return SendStringRequest(MSG_LEAVE, group); }

    bool SendGroupMessage(char* group, void* message, int messageSize)
    {
        if (group == NULL || messageSize < 1 || messageSize > MAX_MESSAGE_SIZE || message == NULL)
            return false;
        LockGuard apiGuard(apiLock_);
        uint8_t payload[1 + MAX_NAME_LENGTH + MAX_MESSAGE_SIZE];
        size_t groupSize = PutString(payload, group);
        if (groupSize == 0) return false;
        memcpy(payload + groupSize, message, (size_t)messageSize);
        return Request(MSG_SEND_MESSAGE, payload, (uint32_t)(groupSize + (size_t)messageSize), false);
    }

    void DisconnectClient()
    {
        LockGuard apiGuard(apiLock_);
        bool connected = false;
        {
            LockGuard guard(stateLock_);
            connected = connected_ && !receiveFailed_;
        }
        CloseConnection(connected);
    }

private:
    bool SendStringRequest(uint16_t type, char* text)
    {
        if (text == NULL) return false;
        LockGuard apiGuard(apiLock_);
        uint8_t payload[1 + MAX_NAME_LENGTH];
        size_t size = PutString(payload, text);
        return size != 0 && Request(type, payload, (uint32_t)size, false);
    }

    /* Caller serializes requests through apiLock_; the receiver is the sole reader. */
    bool Request(uint16_t type, const uint8_t* payload, uint32_t size, bool allowConnecting)
    {
        SOCKET socket;
        {
            LockGuard guard(stateLock_);
            if (socket_ == INVALID_SOCKET || receiveFailed_ || (!connected_ && !allowConnecting)) return false;
            socket = socket_;
            expectedRequest_ = type;
            responseReady_ = false;
            responseStatus_ = STATUS_SERVER_ERROR;
            responseEvent_.Reset();
        }

        NetResult sent;
        {
            LockGuard sendGuard(sendLock_);
            sent = SendFrame(socket, type, payload, size);
        }
        if (sent != NET_OK)
        {
            MarkReceiveFailure();
            return false;
        }

        if (!responseEvent_.Wait()) return false;
        LockGuard guard(stateLock_);
        if (receiveFailed_ || !responseReady_) return false;
        if (responseStatus_ == STATUS_OK && type == MSG_CONNECT) connected_ = true;
        return responseStatus_ == STATUS_OK;
    }

    static DWORD WINAPI ReceiveThread(LPVOID parameter)
    {
        ClientState* self = static_cast<ClientState*>(parameter);
        SOCKET socket;
        {
            LockGuard guard(self->stateLock_);
            socket = self->socket_;
        }

        uint8_t payload[MAX_PAYLOAD_SIZE];
        FrameHeader header;
        while (RecvFrame(socket, &header, payload, sizeof(payload)) == NET_OK)
        {
            if (!self->HandleFrame(header, payload))
            {
                self->MarkReceiveFailure();
                shutdown(socket, SD_BOTH);
                return 1;
            }
        }
        self->MarkReceiveFailure();
        return 0;
    }

    bool HandleFrame(const FrameHeader& header, const uint8_t* payload)
    {
        if (header.type == MSG_RESPONSE)
        {
            if (header.size != 4) return false;
            uint16_t requestType = GetU16BE(payload);
            uint16_t status = GetU16BE(payload + 2);
            if ((requestType != MSG_CONNECT && requestType != MSG_JOIN &&
                 requestType != MSG_LEAVE && requestType != MSG_SEND_MESSAGE) ||
                status > STATUS_SERVER_ERROR)
                return false;

            LockGuard guard(stateLock_);
            if (requestType != expectedRequest_ || expectedRequest_ == 0) return false;
            responseStatus_ = status;
            responseReady_ = true;
            expectedRequest_ = 0;
            responseEvent_.Set();
            return true;
        }
        if (header.type == MSG_DELIVER) return HandleDelivery(payload, header.size);
        if (header.type == MSG_MISSED_NOTICE) return HandleMissedNotice(payload, header.size);
        return false;
    }

    bool HandleDelivery(const uint8_t* payload, size_t size)
    {
        char group[MAX_NAME_LENGTH + 1];
        size_t used = GetString(payload, size, group);
        if (used == 0 || size < used + 8) return false;
        uint64_t id = GetU64BE(payload + used);
        size_t dataSize = size - used - 8;
        if (id == 0 || dataSize == 0 || dataSize > MAX_MESSAGE_SIZE) return false;

        ClientReceiveCallback callback;
        void* context;
        bool duplicate;
        {
            LockGuard guard(stateLock_);
            uint64_t* previous = lastMessageIds_.Get(group);
            duplicate = previous != NULL && id <= *previous;
            if (!duplicate && !lastMessageIds_.Put(group, id)) return false;
            callback = callback_;
            context = callbackContext_;
        }

        if (!duplicate && callback != NULL)
            callback(MSG_DELIVER, group, id, id, payload + used + 8, dataSize, context);

        uint8_t ack[1 + MAX_NAME_LENGTH + 8];
        size_t groupSize = PutString(ack, group);
        if (groupSize == 0) return false;
        PutU64BE(ack + groupSize, id);
        SOCKET socket;
        {
            LockGuard guard(stateLock_);
            socket = socket_;
        }
        if (socket == INVALID_SOCKET) return false;
        LockGuard sendGuard(sendLock_);
        return SendFrame(socket, MSG_ACK, ack, (uint32_t)(groupSize + 8)) == NET_OK;
    }

    bool HandleMissedNotice(const uint8_t* payload, size_t size)
    {
        char group[MAX_NAME_LENGTH + 1];
        size_t used = GetString(payload, size, group);
        if (used == 0 || size != used + 16) return false;
        uint64_t first = GetU64BE(payload + used);
        uint64_t last = GetU64BE(payload + used + 8);
        if (first == 0 || last < first) return false;

        ClientReceiveCallback callback;
        void* context;
        {
            LockGuard guard(stateLock_);
            uint64_t* previous = lastMessageIds_.Get(group);
            if (previous == NULL)
            {
                if (!lastMessageIds_.Put(group, last)) return false;
            }
            else if (last > *previous) *previous = last;
            callback = callback_;
            context = callbackContext_;
        }
        if (callback != NULL)
            callback(MSG_MISSED_NOTICE, group, first, last, NULL, 0, context);
        return true;
    }

    void MarkReceiveFailure()
    {
        LockGuard guard(stateLock_);
        receiveFailed_ = true;
        connected_ = false;
        if (expectedRequest_ != 0) responseEvent_.Set();
    }

    void CloseConnection(bool sendDisconnect)
    {
        SOCKET socket;
        HANDLE receiver;
        bool cleanupNet;
        {
            LockGuard sendGuard(sendLock_);
            {
                LockGuard guard(stateLock_);
                socket = socket_;
                receiver = receiver_;
                cleanupNet = netStarted_;
            }
            if (sendDisconnect && socket != INVALID_SOCKET)
                (void)SendFrame(socket, MSG_DISCONNECT, NULL, 0);
            {
                LockGuard guard(stateLock_);
                if (socket_ == socket) socket_ = INVALID_SOCKET;
                if (receiver_ == receiver) receiver_ = NULL;
                netStarted_ = false;
                connected_ = false;
                receiveFailed_ = false;
                expectedRequest_ = 0;
                responseReady_ = false;
            }
        }

        if (socket != INVALID_SOCKET) shutdown(socket, SD_BOTH);
        if (receiver != NULL)
        {
            WaitForSingleObject(receiver, INFINITE);
            CloseHandle(receiver);
        }
        if (socket != INVALID_SOCKET) closesocket(socket);
        if (cleanupNet) NetCleanup();
    }

    CriticalSection apiLock_;
    CriticalSection sendLock_;
    CriticalSection stateLock_;
    Event responseEvent_;
    SOCKET socket_;
    HANDLE receiver_;
    bool connected_;
    bool receiveFailed_;
    bool netStarted_;
    uint16_t expectedRequest_;
    bool responseReady_;
    uint16_t responseStatus_;
    ClientReceiveCallback callback_;
    void* callbackContext_;
    char name_[MAX_NAME_LENGTH + 1];
    HashMap<uint64_t> lastMessageIds_;
};

static ClientState& State()
{
    static ClientState state;
    return state;
}

void SetReceiveCallback(ClientReceiveCallback callback, void* context)
{
    State().SetCallback(callback, context);
}

bool Connect(char* name) { return State().ConnectClient(name); }
bool Join(char* group) { return State().JoinGroup(group); }
bool Leave(char* group) { return State().LeaveGroup(group); }
bool SendMessage(char* group, void* message, int messageSize)
{
    return State().SendGroupMessage(group, message, messageSize);
}
void Disconnect() { State().DisconnectClient(); }

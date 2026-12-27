/**
 * @file Net.cpp
 * @brief Implementacija funkcija iz Net.h.
 */
#include "Net.h"
#include "Endian.h"
#include <string.h>

bool NetStartup()
{
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

void NetCleanup() { WSACleanup(); }

bool SetNoDelay(SOCKET s)
{
    BOOL on = TRUE;
    return setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&on, sizeof(on)) == 0;
}

NetResult SendAll(SOCKET s, const void* data, size_t length)
{
    const char* p = (const char*)data;
    while (length > 0)
    {
        int chunk = length > 0x7FFFFFFF ? 0x7FFFFFFF : (int)length;
        int sent = send(s, p, chunk, 0);
        if (sent == SOCKET_ERROR) return NET_ERROR;
        p += sent;
        length -= (size_t)sent;
    }
    return NET_OK;
}

NetResult RecvAll(SOCKET s, void* data, size_t length)
{
    char* p = (char*)data;
    size_t done = 0;
    while (done < length)
    {
        size_t left = length - done;
        int chunk = left > 0x7FFFFFFF ? 0x7FFFFFFF : (int)left;
        int received = recv(s, p + done, chunk, 0);
        if (received == 0) return done == 0 ? NET_CLOSED : NET_ERROR;
        if (received == SOCKET_ERROR) return NET_ERROR;
        done += (size_t)received;
    }
    return NET_OK;
}

NetResult SendFrame(SOCKET s, uint16_t type, const void* payload, uint32_t size)
{
    if (size > MAX_PAYLOAD_SIZE) return NET_TOO_LARGE;
    if (size > 0 && payload == NULL) return NET_ERROR;

    uint8_t frame[FRAME_HEADER_SIZE + MAX_PAYLOAD_SIZE];
    PutU16BE(frame, type);
    PutU32BE(frame + 2, size);
    if (size > 0) memcpy(frame + FRAME_HEADER_SIZE, payload, size);
    return SendAll(s, frame, FRAME_HEADER_SIZE + size);
}

NetResult RecvFrame(SOCKET s, FrameHeader* header, void* payload, size_t capacity)
{
    uint8_t raw[FRAME_HEADER_SIZE];
    NetResult result = RecvAll(s, raw, sizeof(raw));
    if (result != NET_OK) return result;

    header->type = GetU16BE(raw);
    header->size = GetU32BE(raw + 2);
    if (header->size > MAX_PAYLOAD_SIZE || header->size > capacity) return NET_TOO_LARGE;
    if (header->size == 0) return NET_OK;

    result = RecvAll(s, payload, header->size);
    return result == NET_CLOSED ? NET_ERROR : result; /* prekid usred okvira */
}

size_t PutString(uint8_t* out, const char* text)
{
    size_t length = strnlen(text, MAX_NAME_LENGTH + 1);
    if (!IsValidNameLength(length)) return 0;
    out[0] = (uint8_t)length;
    memcpy(out + 1, text, length);
    return 1 + length;
}

size_t GetString(const uint8_t* in, size_t available, char (&out)[MAX_NAME_LENGTH + 1])
{
    if (available < 1) return 0;
    size_t length = in[0];
    if (!IsValidNameLength(length) || available < 1 + length) return 0;
    if (memchr(in + 1, '\0', length) != NULL) return 0; /* nula bi skratila ime */
    memcpy(out, in + 1, length);
    out[length] = '\0';
    return 1 + length;
}

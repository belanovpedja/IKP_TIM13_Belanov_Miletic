/**
 * @file Session.cpp
 */
#include "Session.h"
#include "Endian.h"
#include <string.h>

Session::Session(SOCKET socket, ReadyCallback ready, void* context)
    : refs_(1), socket_(socket), ready_(ready), context_(context), readyNext_(NULL), scheduled_(false), closed_(false)
{
    name[0] = '\0';
}

Session::~Session()
{
    Close();
    if (socket_ != INVALID_SOCKET) closesocket(socket_);
}

void Session::AddRef() { InterlockedIncrement(&refs_); }

void Session::Release()
{
    if (InterlockedDecrement(&refs_) == 0) delete this;
}

void Session::Push(Message* message)
{
    if (message == NULL) return;
    bool notify = false;
    {
        LockGuard guard(lock_);
        if (closed_ || !queue_.Push(message)) return;
        message->AddRef();
        if (!scheduled_) { scheduled_ = true; notify = true; AddRef(); }
    }
    if (notify) ready_(this, context_);
}

void Session::PushOwned(Message* message)
{
    Push(message);
    if (message != NULL) message->Release();
}

Message* Session::Next()
{
    LockGuard guard(lock_);
    Message* message = NULL;
    if (!queue_.Pop(&message)) scheduled_ = false;
    return message;
}

void Session::ReplaceWithNotice(const char* group, uint64_t id)
{
    LockGuard guard(lock_);
    Message** slot = queue_.FindFirst([group, id](Message* m) {
        return m->Type() == MSG_DELIVER && m->Id() == id && strcmp(m->Group(), group) == 0;
    });
    if (slot == NULL) return;
    Message* notice = Message::Missed(group, id, id);
    if (notice == NULL) return;
    (*slot)->Release();
    *slot = notice;
}

void Session::Close()
{
    LockGuard guard(lock_);
    closed_ = true;
    Message* message = NULL;
    while (queue_.Pop(&message)) message->Release();
}

void Session::Shutdown() { shutdown(socket_, SD_BOTH); }

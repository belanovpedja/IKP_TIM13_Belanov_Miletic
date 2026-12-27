/**
 * @file TempSender.cpp
 */
#include "TempSender.h"
#include "Net.h"

bool TempSender::Start()
{
    HANDLE thread = CreateThread(NULL, 0, Run, this, 0, NULL);
    if (thread == NULL) return false;
    CloseHandle(thread);
    return true;
}

void TempSender::Ready(Session* session, void* context)
{
    TempSender* self = static_cast<TempSender*>(context);
    {
        LockGuard guard(self->lock_);
        if (!self->ready_.Push(session)) return; /* bez memorije: sesija se ne opsluzuje */
    }
    self->items_.Release();
}

DWORD WINAPI TempSender::Run(LPVOID parameter)
{
    TempSender* self = static_cast<TempSender*>(parameter);
    while (self->items_.Wait())
    {
        Session* session = NULL;
        {
            LockGuard guard(self->lock_);
            self->ready_.Pop(&session);
        }
        while (Message* message = session->Next())
        {
            if (SendFrame(session->Socket(), message->Type(), message->Payload(), message->Size()) != NET_OK)
                session->Shutdown();
            message->Release();
        }
        session->Release();
    }
    return 0;
}

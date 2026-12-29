/**
 * @file ClientLib.h
 * @brief Javni interfejs klijentske biblioteke (prema zadatku 13).
 *
 * Publicni interfejs klijenta za Group Communication Service.
 */
#pragma once

#include "Common.h"
#include "Protocol.h"

/**
 * @brief Dogadjaj primljen sa servera.
 * Za MSG_DELIVER, ID polja su jednaka messageId, a message pokazuje na podatke.
 * Za MSG_MISSED_NOTICE, message je NULL, a ID polja opisuju propusteni opseg.
 * group i message vaze samo tokom callback-a. Callback radi na prijemnoj niti i ne
 * sme pozivati Connect/Join/Leave/SendMessage/Disconnect (ti pozivi cekaju prijemnu nit).
 */
typedef void (*ClientReceiveCallback)(uint16_t type, const char* group,
    uint64_t firstMessageId, uint64_t lastMessageId,
    const void* message, size_t messageSize, void* context);

/** @brief Postavlja callback za MSG_DELIVER i MSG_MISSED_NOTICE. Moze biti NULL. */
void SetReceiveCallback(ClientReceiveCallback callback, void* context);

/** @brief Povezuje se na server pod jedinstvenim imenom. @return true ako uspe. */
bool Connect(char* name);

/** @brief Učlanjuje se u grupu (grupa se kreira ako ne postoji). @return true ako uspe. */
bool Join(char* group);

/** @brief Napušta grupu. @return true ako uspe. */
bool Leave(char* group);

/** @brief Šalje poruku svim članovima grupe. @return true ako uspe. */
bool SendMessage(char* group, void* message, int messageSize);

/**
 * @brief Prekida vezu sa serverom (članstva u grupama ostaju na serveru).
 * Connect koristi localhost:IKP_DEFAULT_PORT. Ponovni Connect istim imenom cuva
 * lokalnu evidenciju primljenih poruka radi odbacivanja duplikata.
 */
void Disconnect();

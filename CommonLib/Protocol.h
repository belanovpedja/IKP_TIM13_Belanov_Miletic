/**
 * @file Protocol.h
 * @brief Specifikacija protokola između klijenata i servera (TCP).
 *
 * ============================== OKVIR (FRAME) ==============================
 * Svaka poruka na žici je okvir: ZAGLAVLJE (6 bajtova) + SADRŽAJ (header.size bajtova).
 *
 *     offset 0   uint16  type   (MessageType)
 *     offset 2   uint32  size   (broj bajtova sadržaja koji slede, 0..MAX_PAYLOAD_SIZE)
 *
 * Svi višebajtni brojevi se prenose u mrežnom redosledu (Big Endian), vidi Endian.h.
 * Struktura se NIKAD ne šalje direktno (padding), već se serijalizuje bajt po bajt.
 * Primalac PRE alokacije proverava size <= MAX_PAYLOAD_SIZE; u suprotnom prekida vezu.
 *
 * ======================= OSNOVNI TIPOVI U SADRŽAJU =======================
 *   string : uint8 len (1..MAX_NAME_LENGTH), pa len bajtova (ASCII, BEZ završne nule)
 *   u16/u32/u64 : Big Endian
 *   data   : sirovi bajtovi poruke; dužina = ostatak sadržaja (size - ostala polja)
 *
 * Imena klijenata i grupa razlikuju velika i mala slova ("Pera" != "pera").
 *
 * ============== KLIJENT -> SERVER (zahtevi) ==============
 *   MSG_CONNECT      : string name
 *   MSG_JOIN         : string group
 *   MSG_LEAVE        : string group
 *   MSG_SEND_MESSAGE : string group, data[1..MAX_MESSAGE_SIZE]
 *   MSG_ACK          : string group, u64 messageId      (potvrda prijema)
 *   MSG_DISCONNECT   : (prazan sadržaj, size = 0)
 *
 * ============== SERVER -> KLIJENT ==============
 *   MSG_RESPONSE      : u16 requestType (tip zahteva na koji se odgovara), u16 status (Status)
 *   MSG_DELIVER       : string group, u64 messageId, data
 *   MSG_MISSED_NOTICE : string group, u64 firstMissedId, u64 lastMissedId   (opseg, uključivo)
 *
 * ======================== PRAVILA PONAŠANJA ========================
 *  1. Odgovor (MSG_RESPONSE) dobijaju Connect, Join, Leave i SendMessage. Za SendMessage
 *     OK znači samo "zahtev primljen u red servera", a ne "isporučeno članovima".
 *     Disconnect nema odgovor: klijent posle slanja zatvara socket, server ga takođe zatvara.
 *  2. Dok klijent nije uspešno izvršio Connect, svi zahtevi osim Connect vraćaju
 *     STATUS_NOT_CONNECTED.
 *  3. Posle uspešnog Connect-a, odgovor MSG_RESPONSE(OK) se šalje PRE bilo kog
 *     MSG_DELIVER / MSG_MISSED_NOTICE (važi i za ponovno povezivanje).
 *  4. messageId je 64-bitni i JEDINSTVEN U OKVIRU GRUPE (svaka grupa ima svoj brojač;
 *     različite grupe mogu imati poruke sa istim messageId). Prva poruka grupe ima
 *     messageId = FIRST_MESSAGE_ID. Vrednost 0 se ne koristi.
 *  5. ACK nosi IME GRUPE + messageId, jer se nextMessageId vodi po grupi. Server na ACK
 *     postavlja nextMessageId člana u toj grupi na messageId + 1 (nikad ne smanjuje).
 *  6. Isporuka je "bar jednom": poruka koja je stigla ali čiji ACK nije stigao pre prekida
 *     veze biće poslata ponovo posle povezivanja. Klijent zato odbacuje duplikate po
 *     (grupa, messageId).
 *  7. Redosled: unutar jedne grupe poruke stižu rastućim messageId. Ako je član propustio
 *     poruke zbog prelivanja bafera, MSG_MISSED_NOTICE za taj opseg stiže PRE prve
 *     sledeće MSG_DELIVER poruke te grupe.
 *  8. Neispravan okvir (nepoznat tip, prevelik size, loš sadržaj) server tretira kao
 *     STATUS_INVALID_REQUEST ako može da ga ostavi u toku veze, a ako je tok pokvaren
 *     (npr. size > MAX_PAYLOAD_SIZE) prekida vezu.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

/* ------------------------------ Konstante ------------------------------ */

/** @brief Podrazumevani TCP port servera. */
#define IKP_DEFAULT_PORT 27015

/** @brief Maksimalna dužina imena klijenta ili grupe (bez završne nule). */
#define MAX_NAME_LENGTH 32

/** @brief Maksimalna veličina korisničke poruke (data) u bajtovima. */
#define MAX_MESSAGE_SIZE 4096

/**
 * @brief Maksimalan sadržaj jednog okvira.
 * Najveći sadržaj je MSG_DELIVER: 1 (len) + MAX_NAME_LENGTH + 8 (messageId) + MAX_MESSAGE_SIZE.
 */
#define MAX_PAYLOAD_SIZE (1 + MAX_NAME_LENGTH + 8 + MAX_MESSAGE_SIZE)

/** @brief Veličina zaglavlja okvira na žici (uint16 type + uint32 size). */
#define FRAME_HEADER_SIZE 6

/** @brief messageId prve poruke u grupi (0 je rezervisano kao "nema poruke"). */
#define FIRST_MESSAGE_ID ((uint64_t)1)

/**
 * @brief Podrazumevani kapacitet kružnog bafera grupe (M).
 * Mora biti >= ~10.000 da bi stress test ponovnog povezivanja isporučio sve propuštene
 * poruke. Kapacitet treba da bude parametar servera, pa se za testiranje prelivanja
 * koristi mali kapacitet (npr. 5).
 */
#define DEFAULT_GROUP_CAPACITY 16384

/* ------------------------------ Tipovi poruka ------------------------------ */

/** @brief Tip okvira (polje type u zaglavlju). */
enum MessageType : uint16_t
{
    /* klijent -> server */
    MSG_CONNECT      = 1,
    MSG_JOIN         = 2,
    MSG_LEAVE        = 3,
    MSG_SEND_MESSAGE = 4,
    MSG_ACK          = 5,
    MSG_DISCONNECT   = 6,

    /* server -> klijent */
    MSG_RESPONSE      = 101,
    MSG_DELIVER       = 102,
    MSG_MISSED_NOTICE = 103
};

/** @brief Statusni kod u MSG_RESPONSE. */
enum Status : uint16_t
{
    STATUS_OK                 = 0,
    STATUS_NAME_IN_USE        = 1, /**< Connect: klijent sa tim imenom je već povezan */
    STATUS_NOT_CONNECTED      = 2, /**< zahtev pre uspešnog Connect-a */
    STATUS_ALREADY_CONNECTED  = 3, /**< Connect na vezi koja je već povezana */
    STATUS_ALREADY_MEMBER     = 4, /**< Join: već je član grupe */
    STATUS_NOT_MEMBER         = 5, /**< Leave/SendMessage: nije član grupe */
    STATUS_INVALID_REQUEST    = 6, /**< neispravan sadržaj (ime, dužina, nepoznat tip) */
    STATUS_MESSAGE_TOO_LARGE  = 7, /**< poruka veća od MAX_MESSAGE_SIZE ili prazna */
    STATUS_SERVER_ERROR       = 8  /**< interna greška servera (npr. nedostatak memorije) */
};

/* ------------------------------ Zaglavlje ------------------------------ */

/**
 * @brief Zaglavlje okvira u memoriji (nije format na žici; vidi FRAME_HEADER_SIZE).
 * Na žicu se upisuje sa PutU16BE/PutU32BE iz Endian.h, a čita sa GetU16BE/GetU32BE.
 */
struct FrameHeader
{
    uint16_t type; /**< MessageType */
    uint32_t size; /**< dužina sadržaja u bajtovima */
};

/** @brief Da li je tip zahtev koji klijent šalje serveru. */
inline bool IsClientRequestType(uint16_t type)
{
    return type >= MSG_CONNECT && type <= MSG_DISCONNECT;
}

/** @brief Da li je tip poruka koju server šalje klijentu. */
inline bool IsServerMessageType(uint16_t type)
{
    return type == MSG_RESPONSE || type == MSG_DELIVER || type == MSG_MISSED_NOTICE;
}

/** @brief Da li je dužina imena ispravna (1..MAX_NAME_LENGTH). */
inline bool IsValidNameLength(size_t length)
{
    return length >= 1 && length <= MAX_NAME_LENGTH;
}

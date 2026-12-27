/**
 * @file Net.h
 * @brief Zajednicki rad sa TCP soketima i okvirima protokola (vidi Protocol.h).
 *
 * Funkcije rade sa blokirajucim soketima. Ne zakljucavaju nista: u jednom trenutku
 * samo jedna nit sme da salje (i samo jedna da prima) na istom socketu.
 */
#pragma once

#include "Common.h"
#include "Protocol.h"

/** @brief Ishod mrezne operacije. */
enum NetResult
{
    NET_OK = 0,
    NET_CLOSED,    /**< druga strana je uredno zatvorila vezu */
    NET_ERROR,     /**< greska soketa ili veza prekinuta usred okvira */
    NET_TOO_LARGE  /**< sadrzaj veci od dozvoljenog ili od bafera; tok vise nije upotrebljiv */
};

/** @brief WSAStartup (WinSock 2.2). Svaki uspesan poziv upariti sa NetCleanup(). */
bool NetStartup();
/** @brief WSACleanup. */
void NetCleanup();
/** @brief Iskljucuje Nagle-ov algoritam, da mali okviri ne kasne. */
bool SetNoDelay(SOCKET s);

/** @brief Salje tacno length bajtova. */
NetResult SendAll(SOCKET s, const void* data, size_t length);
/** @brief Prima tacno length bajtova. */
NetResult RecvAll(SOCKET s, void* data, size_t length);

/** @brief Salje okvir (zaglavlje + sadrzaj) jednim pozivom. payload sme biti NULL ako je size 0. */
NetResult SendFrame(SOCKET s, uint16_t type, const void* payload, uint32_t size);

/**
 * @brief Prima jedan okvir. Velicina se proverava pre citanja sadrzaja.
 * Tip okvira proverava pozivalac.
 * @param payload  bafer za sadrzaj (preporuka: MAX_PAYLOAD_SIZE bajtova)
 * @param capacity velicina bafera
 */
NetResult RecvFrame(SOCKET s, FrameHeader* header, void* payload, size_t capacity);

/**
 * @brief Upisuje string protokola (uint8 len + bajtovi, bez nule).
 * @return broj upisanih bajtova (mesta mora biti bar 1 + MAX_NAME_LENGTH) ili 0 ako
 *         duzina imena nije ispravna.
 */
size_t PutString(uint8_t* out, const char* text);

/**
 * @brief Cita string protokola u out i dodaje zavrsnu nulu.
 * @param in,available neprocitani deo sadrzaja
 * @return broj potrosenih bajtova ili 0 ako je sadrzaj neispravan.
 */
size_t GetString(const uint8_t* in, size_t available, char (&out)[MAX_NAME_LENGTH + 1]);

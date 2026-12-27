/**
 * @file Endian.h
 * @brief Upis/čitanje višebajtnih brojeva u mrežnom redosledu bajtova (Big Endian).
 *
 * Header-only, bez zavisnosti od WinSock-a. Koristi se za serijalizaciju zaglavlja i
 * sadržaja poruka (vidi Protocol.h). Podržava i 64-bit vrednosti (messageId).
 * Funkcije ne proveravaju veličinu bafera: pozivalac mora da obezbedi dovoljno bajtova.
 */
#pragma once

#include <stdint.h>

/** @brief Upisuje 16-bitnu vrednost u bafer (Big Endian). */
inline void PutU16BE(uint8_t* p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v);
}

/** @brief Upisuje 32-bitnu vrednost u bafer (Big Endian). */
inline void PutU32BE(uint8_t* p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}

/** @brief Upisuje 64-bitnu vrednost u bafer (Big Endian). */
inline void PutU64BE(uint8_t* p, uint64_t v)
{
    PutU32BE(p, (uint32_t)(v >> 32));
    PutU32BE(p + 4, (uint32_t)(v));
}

/** @brief Čita 16-bitnu vrednost iz bafera (Big Endian). */
inline uint16_t GetU16BE(const uint8_t* p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

/** @brief Čita 32-bitnu vrednost iz bafera (Big Endian). */
inline uint32_t GetU32BE(const uint8_t* p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/** @brief Čita 64-bitnu vrednost iz bafera (Big Endian). */
inline uint64_t GetU64BE(const uint8_t* p)
{
    return ((uint64_t)GetU32BE(p) << 32) | (uint64_t)GetU32BE(p + 4);
}

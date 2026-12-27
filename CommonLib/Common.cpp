/**
 * @file Common.cpp
 * @brief Implementacija zajedničkih pomoćnih funkcija.
 */
#include "Common.h"
#include "Protocol.h"
#include "Endian.h"

/* Provere konstanti protokola u vreme kompajliranja. */
static_assert(FRAME_HEADER_SIZE == sizeof(uint16_t) + sizeof(uint32_t), "zaglavlje: type(2) + size(4)");
static_assert(MAX_PAYLOAD_SIZE == 1 + MAX_NAME_LENGTH + 8 + MAX_MESSAGE_SIZE, "najveci sadrzaj je MSG_DELIVER");
static_assert(MAX_NAME_LENGTH <= 255, "duzina imena staje u jedan bajt (uint8)");
static_assert(DEFAULT_GROUP_CAPACITY >= 10000, "M mora da primi ~10.000 propustenih poruka");

const char* CommonLibVersion()
{
    return "CommonLib 0.1 (skeleton)";
}

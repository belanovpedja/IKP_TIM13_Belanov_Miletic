/**
 * @file ClientLib.h
 * @brief Javni interfejs klijentske biblioteke (prema zadatku 13).
 *
 * STATUS: SKELETON. Potpisi su preuzeti iz teksta zadatka; povratne vrednosti i
 * kodovi grešaka se konačno definišu zajedno sa protokolom (task B2).
 * Implementaciju radi eksercina (task E1).
 */
#pragma once

#include "Common.h"

/** @brief Povezuje se na server pod jedinstvenim imenom. @return true ako uspe. */
bool Connect(char* name);

/** @brief Učlanjuje se u grupu (grupa se kreira ako ne postoji). @return true ako uspe. */
bool Join(char* group);

/** @brief Napušta grupu. @return true ako uspe. */
bool Leave(char* group);

/** @brief Šalje poruku svim članovima grupe. @return true ako uspe. */
bool SendMessage(char* group, void* message, int messageSize);

/** @brief Prekida vezu sa serverom (članstva u grupama ostaju na serveru). */
void Disconnect();

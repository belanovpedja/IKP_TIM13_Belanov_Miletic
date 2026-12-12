/**
 * @file Common.h
 * @brief Zajednički uključeni headeri i makroi za sve projekte (Windows + WinSock2).
 *
 * VAŽNO: Svaki .cpp fajl treba da uključi ovaj header pre ostalih Windows headera.
 * Redosled je bitan: winsock2.h mora pre windows.h.
 */
#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stddef.h>

#pragma comment(lib, "ws2_32.lib")

/* windows.h definiše makro SendMessage (-> SendMessageA/W), što bi pokvarilo
 * naš interfejs SendMessage(group, message, size). Zato ga ovde uklanjamo. */
#ifdef SendMessage
#undef SendMessage
#endif

/** @brief Vraća verziju zajedničke biblioteke (služi i da lib projekat ima bar jedan .cpp). */
const char* CommonLibVersion();

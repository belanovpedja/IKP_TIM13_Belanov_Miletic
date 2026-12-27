/**
 * @file main.cpp
 * @brief Ulaz servera: Server.exe [port] [M]
 */
#include "Server.h"
#include "Net.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv)
{
    int port = argc > 1 ? atoi(argv[1]) : IKP_DEFAULT_PORT;
    int capacity = argc > 2 ? atoi(argv[2]) : DEFAULT_GROUP_CAPACITY;
    if (port <= 0 || port > 65535 || capacity <= 0)
    {
        printf("Upotreba: Server.exe [port] [M]\n");
        return 1;
    }
    if (!NetStartup()) return 1;

    /* static: nitima objekat mora da traje do kraja procesa dok nema urednog gasenja */
    static Server server((size_t)capacity);
    if (!server.Start((uint16_t)port))
    {
        printf("Server nije pokrenut (port %d), greska %d\n", port, WSAGetLastError());
        NetCleanup();
        return 1;
    }
    printf("Server slusa na portu %d, M = %d\n", port, capacity);
    fflush(stdout);
    server.Wait();
    return 0;
}

/**
 * @file main.cpp
 * @brief Pokretac testova: UnitTests.exe [deo imena]
 *
 * Testovi "poznat_" (jos neresen problem) i "stres_" (dugo traju) pokrecu se samo
 * kada se filter navede.
 */
#include "TestFramework.h"
#include "Net.h"
#include <crtdbg.h>
#include <string.h>

/* Nulta inicijalizacija se desava pre konstruktora statickih TestCase objekata. */
static TestCase* g_first;
static TestCase* g_last;
int g_failures;

TestCase::TestCase(const char* n, void (*r)(), bool leak) : name(n), run(r), leakCheck(leak), next(NULL)
{
    if (g_last != NULL) g_last->next = this;
    else g_first = this;
    g_last = this;
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!NetStartup()) return 1;

    int run = 0, failed = 0;
    for (TestCase* t = g_first; t != NULL; t = t->next)
    {
        if (argc > 1 ? strstr(t->name, argv[1]) == NULL : strncmp(t->name, "poznat_", 7) == 0 || strncmp(t->name, "stres_", 6) == 0)
            continue;

        printf("[ RUN ] %s\n", t->name);
        int before = g_failures;
#ifdef _DEBUG
        _CrtMemState start, end, difference;
        _CrtMemCheckpoint(&start);
#endif
        t->run();
#ifdef _DEBUG
        _CrtMemCheckpoint(&end);
        if (t->leakCheck && _CrtMemDifference(&difference, &start, &end))
        {
            ++g_failures;
            printf("    PALO: curenje memorije (%Iu bajtova)\n", difference.lSizes[_NORMAL_BLOCK]);
        }
#endif
        ++run;
        if (g_failures != before) ++failed;
        printf("[ %s ] %s\n", g_failures == before ? "OK " : "PAO", t->name);
    }

    printf("\nTestova: %d, palo: %d\n", run, failed);
    NetCleanup();
    return failed != 0 || run == 0;
}

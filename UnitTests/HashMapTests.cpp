/**
 * @file HashMapTests.cpp
 * @brief Unit testovi za string kljuceve i kopirane vrednosti HashMap-a.
 */
#include "Tests.h"
#include "TestSupport.h"
#include "HashMap.h"

bool RunHashMapTests()
{
    printf("HashMap:\n");
    bool allPassed = true;
    HashMap<int> map(2);

    if (!CheckTest("prazna mapa i trazenje nepostojeceg kljuca",
                   map.Size() == 0 && map.Get("missing") == NULL && !map.Remove("missing")))
        allPassed = false;

    char mutableKey[] = "first";
    bool inserted = map.Put(mutableKey, 10);
    mutableKey[0] = 'X';
    int* firstValue = map.Get("first");
    if (!CheckTest("Put kopira kljuc i cuva vrednost", inserted && firstValue != NULL &&
                   *firstValue == 10 && map.Get("Xirst") == NULL))
        allPassed = false;

    bool updated = map.Put("first", 11);
    firstValue = map.Get("first");
    if (!CheckTest("Put azurira postojeci kljuc bez dupliranja", updated &&
                   map.Size() == 1 && firstValue != NULL && *firstValue == 11))
        allPassed = false;

    bool caseSensitive = map.Put("First", 12);
    int* capitalValue = map.Get("First");
    firstValue = map.Get("first");
    if (!CheckTest("kljucevi razlikuju velika i mala slova", caseSensitive &&
                   map.Size() == 2 && capitalValue != NULL && *capitalValue == 12 &&
                   firstValue != NULL && *firstValue == 11))
        allPassed = false;

    const char* keys[] = { "k0", "k1", "k2", "k3", "k4", "k5", "k6", "k7" };
    bool grew = true;
    for (int i = 0; i < 8; ++i)
        if (!map.Put(keys[i], 100 + i)) grew = false;
    bool valuesPreserved = map.Size() == 10;
    for (int i = 0; i < 8; ++i)
    {
        int* value = map.Get(keys[i]);
        if (value == NULL || *value != 100 + i) valuesPreserved = false;
    }
    if (!CheckTest("vise unosa i rehash cuvaju sve vrednosti", grew && valuesPreserved))
        allPassed = false;

    int removedValue = 0;
    bool removed = map.Remove("first", &removedValue);
    if (!CheckTest("Remove vraca vrednost i uklanja kljuc", removed && removedValue == 11 &&
                   map.Get("first") == NULL && map.Size() == 9))
        allPassed = false;

    map.Clear();
    if (!CheckTest("Clear prazni mapu", map.Size() == 0 && map.Get("k0") == NULL))
        allPassed = false;
    return allPassed;
}

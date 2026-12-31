# Unit i funkcionalni testovi (31.12.2026)

Pokretanje: `x64\Release\UnitTests.exe [deo imena]`. Rezultat: 17/17 u Debug i Release.
U Debug buildu se proverava i curenje memorije (CRT), osim u ClientLib testu.

| Oblast | Testovi |
|---|---|
| HashMap, CircularBuffer, Queue | osnovne operacije (eksercina) |
| Message | formati okvira, deljenje izmedju redova |
| Clients/Groups | duplo ime, Join/Leave, brisanje po min ACK, prelivanje, ponovno slanje |
| RequestQueue | FIFO i blokiranje kad je pun |
| Net | okviri preko soketa, prevelik i skracen okvir |
| Server i ClientLib | greske, pad veze, 10.000 propustenih, ponovno povezivanje |

10.000 poruka od 100 B posle ponovnog povezivanja (loopback): oko 100-400 ms (zavisi od pokretanja).
Stress test sa brojacima: `stres-2.md`.

## Poznat problem

`UnitTests.exe poznat`: 4 klijenta koja ne citaju zauzmu sva 4 radnika Thread Pool-a
(blokirajuci send). Posiljalac prestaje da dobija odgovore posle 17 poruka od 4096 B.

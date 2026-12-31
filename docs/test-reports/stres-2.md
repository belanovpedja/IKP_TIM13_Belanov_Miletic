# Stress test 2: ponovno povezivanje posle 10.000 propustenih poruka (31.12.2026)

Pokretanje: `docs\test-reports\brojaci.ps1` (Release x64). Sirovi podaci: `stres2.csv`.
Masina: AMD Ryzen 5 5600H (12 logickih), 15 GB RAM. Server i klijenti na istoj masini (loopback).
Ciklus: prekid veze, 10.000 poruka od 100 B, ponovno povezivanje, prijem i ACK. Trajanje ~60 s.

43 ciklusa, redosled i broj poruka ispravni. Prijem 10.000 poruka: prosek 340 ms (min 292, max 406).
Ostala pokretanja istog dana: 51-56 ciklusa, prosek 234-267 ms (vreme varira sa opterecenjem).

| Brojac | Min | Prosek | Max |
|---|---|---|---|
| CPU ukupno % | 23,5 | 29,8 | 40,7 |
| CPU Server % (100 = jedno jezgro) | 89 | 107 | 129 |
| Private Bytes (MB) | 1,4 | 2,7 | 3,9 |
| Niti | 8 | 9,6 | 12 |
| Handle | 82 | 83 | 85 |
| Context switch/s, niti servera | 37.582 | 57.438 | 371.973 |
| Context switch/s, sistem | 102.097 | 110.239 | 121.404 |

- Max za niti servera je veci od sistemskog, pa je to greska merenja; gledati prosek.
- Mrezni brojaci ne obuhvataju loopback, pa izmereni saobracaj nije saobracaj testa.
  Korisni sadrzaj je 1 MB po ciklusu. Za merenje mreze test treba pokrenuti sa dve masine.
